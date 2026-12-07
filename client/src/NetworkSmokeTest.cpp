#include "NetworkSmokeTest.hpp"

#include <array>
#include <chrono>
#include <cmath>
#include <iostream>
#include <map>
#include <optional>
#include <span>
#include <stdexcept>

#include <boost/asio.hpp>

#include "common/net/Framing.hpp"
#include "common/net/Messages.hpp"
#include "common/net/ProtocolError.hpp"

namespace asio = boost::asio;
namespace net = agario::net;
namespace msg = agario::net::msg;
using asio::ip::tcp;
using asio::ip::udp;
using namespace std::chrono_literals;

namespace {

struct TcpFrame {
    net::TcpType type;
    std::vector<std::uint8_t> payload;      // without the type byte
};

// Blocking read of one length-prefixed TCP frame.
TcpFrame readTcpFrame(tcp::socket& socket) {
    std::array<std::uint8_t, net::kTcpLengthPrefixSize> prefix{};
    asio::read(socket, asio::buffer(prefix));
    const std::size_t length = net::decodeTcpLength(prefix.data());
    if (length < 1) throw net::ProtocolError("empty frame");

    std::vector<std::uint8_t> body(length);
    asio::read(socket, asio::buffer(body));
    return {static_cast<net::TcpType>(body[0]),
            std::vector<std::uint8_t>(body.begin() + 1, body.end())};
}

// Waits up to `timeout` for one UDP datagram. Returns its size, or nothing.
std::optional<std::size_t> receiveWithTimeout(asio::io_context& io, udp::socket& socket,
                                              std::array<std::uint8_t, 2048>& buffer,
                                              udp::endpoint& from,
                                              std::chrono::milliseconds timeout) {
    std::optional<std::size_t> result;
    socket.async_receive_from(asio::buffer(buffer), from,
        [&](boost::system::error_code ec, std::size_t n) {
            if (!ec) result = n;
        });

    io.restart();
    io.run_for(timeout);
    if (!result) {                  // timed out: cancel and let the handler finish
        socket.cancel();
        io.restart();
        io.run();
    }
    return result;
}

}  // namespace

namespace agario::client {

void networkSmokeTest(const std::string& host, std::uint16_t port) {
    asio::io_context io;

    // ---- 1. TCP: Hello -> Welcome -------------------------------------------
    tcp::socket tcpSock(io);
    asio::connect(tcpSock, tcp::resolver(io).resolve(host, std::to_string(port)));

    msg::Hello hello;
    hello.nickname = "SmokeTest";
    const auto helloBytes = net::encodeTcp(hello);
    asio::write(tcpSock, asio::buffer(helloBytes));

    TcpFrame frame = readTcpFrame(tcpSock);
    if (frame.type == net::TcpType::Reject) {
        net::ByteReader r(frame.payload);
        throw std::runtime_error("server rejected us, reason " +
                                 std::to_string(static_cast<int>(msg::Reject::read(r).reason)));
    }
    if (frame.type != net::TcpType::Welcome) throw std::runtime_error("expected Welcome");

    net::ByteReader welcomeReader(frame.payload);
    const msg::Welcome welcome = msg::Welcome::read(welcomeReader);
    std::cout << "[tcp] Welcome: player " << welcome.playerId
              << ", udp port " << welcome.udpPort
              << ", world " << welcome.worldWidth << "x" << welcome.worldHeight
              << ", " << int(welcome.tickRate) << " Hz tick, "
              << int(welcome.snapshotRate) << " Hz snapshots\n";

    // ---- 2. TCP: FoodInit and PlayerJoined (including ourselves) -------------
    bool gotFood = false, gotSelf = false;
    for (int i = 0; i < 20 && !(gotFood && gotSelf); ++i) {
        frame = readTcpFrame(tcpSock);
        net::ByteReader r(frame.payload);
        if (frame.type == net::TcpType::FoodInit) {
            std::cout << "[tcp] FoodInit: " << msg::FoodInit::read(r).food.size()
                      << " food items\n";
            gotFood = true;
        } else if (frame.type == net::TcpType::PlayerJoined) {
            const auto pj = msg::PlayerJoined::read(r);
            std::cout << "[tcp] PlayerJoined: " << pj.playerId << " \"" << pj.nickname << "\"\n";
            if (pj.playerId == welcome.playerId) gotSelf = true;
        }
    }

    // ---- 3. UDP: Bind, retry until BindAck -----------------------------------
    udp::socket udpSock(io, udp::v4());
    const udp::endpoint serverUdp(tcpSock.remote_endpoint().address(), welcome.udpPort);
    std::array<std::uint8_t, 2048> buf{};
    udp::endpoint from;

    const auto bindPacket = net::encodeUdp(welcome.playerId, welcome.token, msg::Bind{});
    bool bound = false;
    for (int attempt = 1; attempt <= 10 && !bound; ++attempt) {
        udpSock.send_to(asio::buffer(bindPacket), serverUdp);
        if (const auto n = receiveWithTimeout(io, udpSock, buf, from, 250ms)) {
            net::ByteReader r(std::span<const std::uint8_t>(buf.data(), *n));
            bound = net::readUdpHeader(r).type == net::UdpType::BindAck;
            if (bound) std::cout << "[udp] BindAck after " << attempt << " attempt(s)\n";
        }
    }
    if (!bound) throw std::runtime_error("UDP bind failed");

    // ---- 4. Play for 5 seconds: send Input, receive Snapshots ----------------
    std::uint32_t seq = 0;
    float dirX = 1.f, dirY = 0.f;
    bool dirChosen = false;
    int snapshots = 0;
    std::optional<msg::CellState> first, last;

    const auto start = std::chrono::steady_clock::now();
    const auto end = start + 5s;
    while (std::chrono::steady_clock::now() < end) {
        const msg::Input in{++seq, dirX, dirY};
        const auto inputPacket = net::encodeUdp(welcome.playerId, welcome.token, in);
        udpSock.send_to(asio::buffer(inputPacket), serverUdp);

        const auto n = receiveWithTimeout(io, udpSock, buf, from, 33ms);
        if (!n) continue;

        net::ByteReader r(std::span<const std::uint8_t>(buf.data(), *n));
        const net::UdpHeader header = net::readUdpHeader(r);
        if (header.type != net::UdpType::Snapshot || header.sessionId != welcome.playerId)
            continue;

        const auto snap = msg::Snapshot::read(r);
        ++snapshots;
        for (const msg::CellState& c : snap.cells) {
            if (c.playerId != welcome.playerId) continue;
            if (!first) first = c;
            last = c;
            if (!dirChosen) {                       // head towards the arena centre
                dirX = welcome.worldWidth * 0.5f - c.x;
                dirY = welcome.worldHeight * 0.5f - c.y;
                dirChosen = true;
            }
            if (snapshots % 15 == 1)
                std::cout << "[udp] tick " << snap.tick << ": cell at ("
                          << c.x << ", " << c.y << ") mass " << c.mass
                          << ", lastInputSeq " << snap.lastInputSeq << "\n";
        }
    }

    const double elapsed =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    std::cout << "[udp] " << snapshots << " snapshots in " << elapsed
              << " s (expected ~" << int(elapsed * welcome.snapshotRate) << "), "
              << seq << " inputs sent\n";
    if (first && last) {
        const float dx = last->x - first->x, dy = last->y - first->y;
        std::cout << "[udp] moved " << std::hypot(dx, dy) << " units, avg speed "
                  << std::hypot(dx, dy) / elapsed << " u/s, mass "
                  << first->mass << " -> " << last->mass << "\n";
    }

    // ---- 5. TCP frames that arrived while we were playing --------------------
    tcpSock.non_blocking(true);
    std::vector<std::uint8_t> pending;
    std::array<std::uint8_t, 4096> chunk{};
    for (;;) {
        boost::system::error_code ec;
        const std::size_t n = tcpSock.read_some(asio::buffer(chunk), ec);
        if (ec || n == 0) break;                    // would_block: nothing more to read
        pending.insert(pending.end(), chunk.begin(), chunk.begin() + n);
    }
    std::map<int, int> counts;
    for (std::size_t pos = 0; pending.size() - pos >= 3;) {
        const std::size_t length = net::decodeTcpLength(pending.data() + pos);
        if (pending.size() - pos < net::kTcpLengthPrefixSize + length) break;
        ++counts[pending[pos + net::kTcpLengthPrefixSize]];
        pos += net::kTcpLengthPrefixSize + length;
    }
    std::cout << "[tcp] while playing: " << counts[int(net::TcpType::FoodUpdate)]
              << " FoodUpdate, " << counts[int(net::TcpType::PlayerJoined)]
              << " PlayerJoined, " << counts[int(net::TcpType::PlayerLeft)]
              << " PlayerLeft, " << counts[int(net::TcpType::Died)] << " Died\n";
}

}  // namespace agario::client