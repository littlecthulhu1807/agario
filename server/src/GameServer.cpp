#include "GameServer.h"

#include <iostream>

#include "common/net/Framing.hpp"
#include "common/net/Messages.hpp"
#include "common/net/ProtocolError.hpp"

namespace asio = boost::asio;
namespace msg = agario::net::msg;
using asio::ip::tcp;
using asio::ip::udp;
using boost::system::error_code;

namespace agario::server {

namespace {

constexpr std::size_t kMaxConnections = 4 * net::kMaxPlayers;
constexpr auto kHandshakeTimeout = std::chrono::seconds(5);
constexpr auto kUdpTimeout       = std::chrono::seconds(10);
constexpr auto kTickInterval     = std::chrono::nanoseconds(1'000'000'000 / net::kTickRate);
constexpr float kTickDt          = 1.f / net::kTickRate;
constexpr std::uint32_t kSnapshotEveryNTicks = net::kTickRate / net::kSnapshotRate;
static_assert(net::kTickRate % net::kSnapshotRate == 0,
              "snapshot rate must divide tick rate evenly");

template <class Msg>
Buffer makeTcp(const Msg& m) {
    return std::make_shared<const std::vector<std::uint8_t>>(net::encodeTcp(m));
}

template <class Msg>
Buffer makeUdp(const Session& s, const Msg& m) {
    return std::make_shared<const std::vector<std::uint8_t>>(
        net::encodeUdp(s.id(), s.token(), m));
}

bool validNickname(const std::string& n) {
    if (n.empty() || n.size() > net::kMaxNicknameBytes) return false;
    bool visible = false;
    for (const unsigned char c : n) {
        if (c < 0x20 || c == 0x7F) return false;     // control characters
        if (c != ' ') visible = true;
    }
    return visible;                                   // not just spaces
}

}  // namespace

GameServer::GameServer(asio::io_context& io, UdpChannel& udp, GameConfig config)
    : udp_(udp), world_(config), timer_(io) {}

void GameServer::start() {
    udp_.setHandler([this](const udp::endpoint& from, std::span<const std::uint8_t> data) {
        onUdpPacket(from, data);
    });
    udp_.start();

    nextTick_ = Clock::now() + kTickInterval;
    scheduleTick();
}

// ---- connections -----------------------------------------------------------

void GameServer::onConnection(tcp::socket socket) {
    if (sessions_.size() >= kMaxConnections) {
        std::cout << "[tcp] too many connections, refusing one\n";
        return;                                       // socket closes on destruction
    }
    const std::uint32_t id = nextSessionId_++;
    auto session = std::make_shared<Session>(std::move(socket), id, *this);
    sessions_.emplace(id, session);
    std::cout << "[tcp] connection " << id << " accepted\n";
    session->start();
}

void GameServer::onSessionClosed(Session& s) {
    const std::uint32_t id = s.id();
    const bool wasJoined = s.joined();
    sessions_.erase(id);                              // don't touch `s` after this
    if (!wasJoined) return;

    world_.removePlayer(id);
    broadcastTcp(makeTcp(msg::PlayerLeft{id}));
    std::cout << "[game] player " << id << " left (" << joinedCount() << " online)\n";
}

// ---- TCP messages ----------------------------------------------------------

void GameServer::onTcpMessage(Session& s, net::TcpType type, net::ByteReader& payload) {
    switch (type) {
    case net::TcpType::Hello: {
        if (s.joined()) throw net::ProtocolError("duplicate Hello");
        const msg::Hello hello = msg::Hello::read(payload);
        handleHello(s, hello.nickname, hello.protocolVersion);
        break;
    }
    case net::TcpType::Respawn:
        if (!s.joined()) throw net::ProtocolError("Respawn before Hello");
        world_.respawn(s.id());                       // no-op if the player is alive
        break;
    default:
        throw net::ProtocolError("unexpected TCP message type");
    }
}

void GameServer::handleHello(Session& s, const std::string& nickname,
                             std::uint16_t protocolVersion) {
    if (protocolVersion != net::kProtocolVersion)
        return reject(s, net::RejectReason::BadVersion);
    if (!validNickname(nickname))
        return reject(s, net::RejectReason::BadNickname);
    if (joinedCount() >= net::kMaxPlayers)
        return reject(s, net::RejectReason::ServerFull);

    s.markJoined(nickname, tokenSource_());
    world_.addPlayer(s.id(), nickname);

    msg::Welcome welcome;
    welcome.playerId = s.id();
    welcome.token = s.token();
    welcome.udpPort = udp_.localPort();
    welcome.tickRate = net::kTickRate;
    welcome.snapshotRate = net::kSnapshotRate;
    welcome.worldWidth = world_.config().worldWidth;
    welcome.worldHeight = world_.config().worldHeight;
    s.send(makeTcp(welcome));

    msg::FoodInit foodInit;
    foodInit.food.reserve(world_.food().size());
    for (const Food& f : world_.food())
        foodInit.food.push_back({f.id, f.pos.x, f.pos.y});
    s.send(makeTcp(foodInit));

    // Everyone already online, including the new player themselves.
    for (const auto& [id, other] : sessions_)
        if (other->joined())
            s.send(makeTcp(msg::PlayerJoined{id, other->nickname()}));

    // Tell everybody else about the newcomer.
    broadcastTcp(makeTcp(msg::PlayerJoined{s.id(), nickname}), s.id());

    std::cout << "[game] player " << s.id() << " \"" << nickname << "\" joined ("
              << joinedCount() << " online)\n";
}

void GameServer::reject(Session& s, net::RejectReason reason) {
    std::cout << "[game] rejecting connection " << s.id() << ", reason "
              << static_cast<int>(reason) << "\n";
    s.sendThenClose(makeTcp(msg::Reject{reason}));
}

// ---- UDP messages ----------------------------------------------------------

void GameServer::onUdpPacket(const udp::endpoint& from, std::span<const std::uint8_t> data) {
    try {
        net::ByteReader r(data);
        const net::UdpHeader header = net::readUdpHeader(r);

        // Unknown session or wrong token: drop silently, never reply.
        const auto it = sessions_.find(header.sessionId);
        if (it == sessions_.end()) return;
        Session& s = *it->second;
        if (!s.joined() || s.token() != header.token) return;

        s.touchUdp();

        switch (header.type) {
        case net::UdpType::Bind:
            s.bindUdp(from);                          // may be repeated; always re-ack
            udp_.send(from, makeUdp(s, msg::BindAck{}));
            break;
        case net::UdpType::Input: {
            if (!s.udpBound()) return;
            const msg::Input in = msg::Input::read(r);
            world_.setInput(s.id(), in.seq, in.dirX, in.dirY);
            break;
        }
        default:
            break;
        }
    } catch (const net::ProtocolError&) {
        // malformed datagram: ignore
    }
}

// ---- tick loop -------------------------------------------------------------

void GameServer::scheduleTick() {
    timer_.expires_at(nextTick_);
    timer_.async_wait([this](error_code ec) {
        if (ec) return;                               // cancelled

        onTick();

        nextTick_ += kTickInterval;
        if (nextTick_ < Clock::now() - 5 * kTickInterval) {
            std::cout << "[warn] server is running behind, resetting tick schedule\n";
            nextTick_ = Clock::now();
        }
        scheduleTick();
    });
}

void GameServer::onTick() {
    const TickEvents events = world_.tick(kTickDt);
    broadcastEvents(events);

    const std::uint32_t tick = world_.tickCount();
    if (tick % kSnapshotEveryNTicks == 0) sendSnapshots();
    if (tick % net::kTickRate == 0) housekeeping();   // once per second
}

void GameServer::broadcastEvents(const TickEvents& events) {
    if (!events.foodEaten.empty() || !events.foodSpawned.empty()) {
        msg::FoodUpdate update;
        update.eaten = events.foodEaten;
        for (const Food& f : events.foodSpawned)
            update.spawned.push_back({f.id, f.pos.x, f.pos.y});
        broadcastTcp(makeTcp(update));
    }

    for (const Death& d : events.deaths) {
        std::cout << "[game] player " << d.victimId << " was eaten by " << d.killerId << "\n";
        if (Session* victim = findSession(d.victimId))
            victim->send(makeTcp(msg::Died{d.killerId, d.finalMass}));
    }
}

void GameServer::sendSnapshots() {
    msg::Snapshot snapshot;
    snapshot.tick = world_.tickCount();
    for (const auto& [id, p] : world_.players())
        if (p.alive) snapshot.cells.push_back({id, p.pos.x, p.pos.y, p.mass});

    // Same cells for everyone; only lastInputSeq differs per recipient.
    for (const auto& [id, s] : sessions_) {
        if (!s->joined() || !s->udpBound()) continue;
        const Player* p = world_.find(id);
        snapshot.lastInputSeq = p ? p->lastInputSeq : 0;
        udp_.send(s->udpEndpoint(), makeUdp(*s, snapshot));
    }
}

void GameServer::housekeeping() {
    const auto now = Clock::now();
    for (const auto& [id, s] : sessions_) {
        // close() never modifies sessions_; removal happens later via onSessionClosed.
        if (!s->joined() && now - s->connectedAt() > kHandshakeTimeout) {
            std::cout << "[tcp] connection " << id << " never sent Hello, dropping\n";
            s->close();
        } else if (s->joined() && now - s->lastUdpActivity() > kUdpTimeout) {
            std::cout << "[game] player " << id << " timed out (no UDP), dropping\n";
            s->close();
        }
    }

    if (world_.tickCount() % (net::kTickRate * 10u) == 0 && joinedCount() > 0)
        std::cout << "[stats] players=" << joinedCount()
                  << " food=" << world_.food().size() << "\n";
}

// ---- helpers ---------------------------------------------------------------

void GameServer::broadcastTcp(const Buffer& frame, std::uint32_t exceptId) {
    for (const auto& [id, s] : sessions_)
        if (s->joined() && id != exceptId) s->send(frame);
}

Session* GameServer::findSession(std::uint32_t id) {
    const auto it = sessions_.find(id);
    return it == sessions_.end() ? nullptr : it->second.get();
}

std::size_t GameServer::joinedCount() const {
    std::size_t n = 0;
    for (const auto& [id, s] : sessions_)
        if (s->joined()) ++n;
    return n;
}

}
