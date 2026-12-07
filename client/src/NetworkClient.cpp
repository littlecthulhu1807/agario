#include "NetworkClient.h"

#include "TimeUtil.h"
#include "common/net/ProtocolError.hpp"

namespace asio = boost::asio;
namespace msg = agario::net::msg;
using asio::ip::tcp;
using asio::ip::udp;
using boost::system::error_code;

namespace {
constexpr auto kBindRetry = std::chrono::milliseconds(250);
constexpr auto kBindTimeout = std::chrono::seconds(5);
constexpr auto kSilenceTimeout = std::chrono::seconds(5);

const char* rejectText(agario::net::RejectReason reason) {
    switch (reason) {
    case agario::net::RejectReason::ServerFull:  return "The server is full";
    case agario::net::RejectReason::BadVersion:  return "Client and server versions do not match";
    case agario::net::RejectReason::BadNickname: return "The server rejected your nickname";
    }
    return "Rejected by the server";
}
}  // namespace

namespace agario::client {

NetworkClient::NetworkClient(asio::io_context& io, ClientWorld& world)
    : world_(world), resolver_(io), tcp_(io), udp_(io), bindTimer_(io) {}

NetworkClient::~NetworkClient() { closeSockets(); }

// ---- state -----------------------------------------------------------------

void NetworkClient::setState(ConnectionState state, std::string text) {
    state_ = state;
    status_ = std::move(text);
}

// Terminal states (Rejected / Disconnected) are never overwritten, so the
// first, most meaningful error message wins.
void NetworkClient::fail(const std::string& reason) {
    if (state_ == ConnectionState::Rejected || state_ == ConnectionState::Disconnected) return;
    setState(ConnectionState::Disconnected, reason);
    closeSockets();
}

void NetworkClient::closeSockets() {
    error_code ec;
    bindTimer_.cancel();
    resolver_.cancel();
    tcp_.shutdown(tcp::socket::shutdown_both, ec);
    tcp_.close(ec);
    udp_.close(ec);
}

void NetworkClient::disconnect() {
    if (state_ != ConnectionState::Rejected && state_ != ConnectionState::Disconnected)
        setState(ConnectionState::Disconnected, "Disconnected");
    closeSockets();
}

void NetworkClient::update() {
    if (state_ == ConnectionState::Playing && Clock::now() - lastSnapshot_ > kSilenceTimeout)
        fail("Lost connection: the server stopped responding");
}

// ---- connecting ------------------------------------------------------------

void NetworkClient::connect(std::string host, std::uint16_t port, std::string nickname) {
    nickname_ = std::move(nickname);
    setState(ConnectionState::Connecting,
             "Connecting to " + host + ":" + std::to_string(port) + "...");

    resolver_.async_resolve(host, std::to_string(port),
        [this](error_code ec, tcp::resolver::results_type results) {
            if (ec == asio::error::operation_aborted) return;
            if (ec) { fail("Cannot find the server: " + ec.message()); return; }

            asio::async_connect(tcp_, results,
                [this](error_code ec, const tcp::endpoint& endpoint) {
                    if (ec == asio::error::operation_aborted) return;
                    if (ec) { fail("Cannot connect: " + ec.message()); return; }
                    onConnected(endpoint);
                });
        });
}

void NetworkClient::onConnected(const tcp::endpoint& server) {
    serverAddress_ = server.address();
    error_code ignored;
    tcp_.set_option(tcp::no_delay(true), ignored);

    setState(ConnectionState::Handshaking, "Joining the game...");
    msg::Hello hello;
    hello.nickname = nickname_;
    sendTcp(net::encodeTcp(hello));
    readHeader();
}

// ---- TCP reading -----------------------------------------------------------

void NetworkClient::readHeader() {
    asio::async_read(tcp_, asio::buffer(header_),
        [this](error_code ec, std::size_t) {
            if (ec == asio::error::operation_aborted) return;
            if (ec) { fail("Connection lost: " + ec.message()); return; }

            const std::size_t length = net::decodeTcpLength(header_.data());
            if (length < 1) { fail("Protocol error: empty frame"); return; }
            readBody(length);
        });
}

void NetworkClient::readBody(std::size_t length) {
    body_.resize(length);
    asio::async_read(tcp_, asio::buffer(body_),
        [this](error_code ec, std::size_t) {
            if (ec == asio::error::operation_aborted) return;
            if (ec) { fail("Connection lost: " + ec.message()); return; }

            try {
                handleFrame();
            } catch (const net::ProtocolError& e) {
                fail(std::string("Protocol error: ") + e.what());
                return;
            }
            if (state_ == ConnectionState::Rejected || state_ == ConnectionState::Disconnected)
                return;                         // no more reading
            readHeader();
        });
}

void NetworkClient::handleFrame() {
    net::ByteReader r(body_);
    const auto type = static_cast<net::TcpType>(r.u8());

    switch (type) {
    case net::TcpType::Welcome:
        onWelcome(msg::Welcome::read(r));
        break;
    case net::TcpType::Reject: {
        const auto reject = msg::Reject::read(r);
        setState(ConnectionState::Rejected, rejectText(reject.reason));
        closeSockets();
        break;
    }
    case net::TcpType::FoodInit:
        world_.onFoodInit(msg::FoodInit::read(r));
        break;
    case net::TcpType::FoodUpdate:
        world_.onFoodUpdate(msg::FoodUpdate::read(r));
        break;
    case net::TcpType::PlayerJoined: {
        const auto joined = msg::PlayerJoined::read(r);
        world_.onPlayerJoined(joined.playerId, joined.nickname);
        break;
    }
    case net::TcpType::Died: {
        const auto died = msg::Died::read(r);
        world_.onDied(died.killerId, died.finalMass);
        break;
    }
    default:
        break;      // PlayerLeft: snapshots already tell us the cell is gone
    }
}

void NetworkClient::onWelcome(const msg::Welcome& welcome) {
    if (state_ != ConnectionState::Handshaking)
        throw net::ProtocolError("unexpected Welcome");

    playerId_ = welcome.playerId;
    token_ = welcome.token;
    world_.onWelcome(welcome);

    udpServer_ = udp::endpoint(serverAddress_, welcome.udpPort);
    udp_.open(serverAddress_.is_v6() ? udp::v6() : udp::v4());

    setState(ConnectionState::Binding, "Opening the UDP channel...");
    bindStart_ = Clock::now();
    receiveUdp();
    sendBind();
}

// ---- TCP writing -----------------------------------------------------------

void NetworkClient::sendTcp(std::vector<std::uint8_t> frame) {
    writeQueue_.push_back(std::make_shared<std::vector<std::uint8_t>>(std::move(frame)));
    if (!writing_) writeNext();
}

void NetworkClient::writeNext() {
    writing_ = true;
    asio::async_write(tcp_, asio::buffer(*writeQueue_.front()),
        [this](error_code ec, std::size_t) {
            if (ec == asio::error::operation_aborted) return;
            if (ec) { fail("Connection lost: " + ec.message()); return; }

            writeQueue_.pop_front();
            if (writeQueue_.empty()) writing_ = false;
            else writeNext();
        });
}

void NetworkClient::sendRespawn() {
    if (state_ != ConnectionState::Playing) return;
    world_.onRespawnRequested();
    sendTcp(net::encodeTcp(msg::Respawn{}));
}

// ---- UDP -------------------------------------------------------------------

void NetworkClient::sendUdp(std::vector<std::uint8_t> bytes) {
    auto packet = std::make_shared<std::vector<std::uint8_t>>(std::move(bytes));
    udp_.async_send_to(asio::buffer(*packet), udpServer_,
        [packet](error_code, std::size_t) {});      // lost UDP packets are fine
}

void NetworkClient::sendBind() {
    if (state_ != ConnectionState::Binding) return;
    if (Clock::now() - bindStart_ > kBindTimeout) {
        fail("UDP handshake timed out (is a firewall blocking UDP?)");
        return;
    }
    sendUdp(net::encodeUdp(playerId_, token_, msg::Bind{}));

    bindTimer_.expires_after(kBindRetry);
    bindTimer_.async_wait([this](error_code ec) {
        if (!ec) sendBind();                        // cancelled -> do nothing
    });
}

void NetworkClient::receiveUdp() {
    udp_.async_receive_from(asio::buffer(udpBuf_), udpSender_,
        [this](error_code ec, std::size_t n) {
            if (ec == asio::error::operation_aborted) return;
            if (!ec) handleUdp(n);
            if (udp_.is_open()) receiveUdp();       // keep listening, also after
                                                    // Windows' connection_reset
        });
}

void NetworkClient::handleUdp(std::size_t length) {
    try {
        net::ByteReader r(std::span<const std::uint8_t>(udpBuf_.data(), length));
        const net::UdpHeader header = net::readUdpHeader(r);
        if (header.sessionId != playerId_ || header.token != token_) return;

        switch (header.type) {
        case net::UdpType::BindAck:
            if (state_ == ConnectionState::Binding) becomePlaying();
            break;
        case net::UdpType::Snapshot: {
            auto snapshot = msg::Snapshot::read(r);
            if (state_ == ConnectionState::Binding) becomePlaying();   // BindAck was lost
            lastSnapshot_ = Clock::now();
            world_.onSnapshot(std::move(snapshot), nowSeconds());
            break;
        }
        default:
            break;
        }
    } catch (const net::ProtocolError&) {
        // malformed datagram: ignore
    }
}

void NetworkClient::becomePlaying() {
    bindTimer_.cancel();
    lastSnapshot_ = Clock::now();
    setState(ConnectionState::Playing, "");
}

void NetworkClient::sendInput(float dirX, float dirY) {
    if (state_ != ConnectionState::Playing) return;
    sendUdp(net::encodeUdp(playerId_, token_, msg::Input{++inputSeq_, dirX, dirY}));
}

}
