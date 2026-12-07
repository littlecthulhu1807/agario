#ifndef AGARIO_SESSION_HPP
#define AGARIO_SESSION_HPP

#include <array>
#include <chrono>
#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <vector>

#include <boost/asio.hpp>

#include "Buffer.hpp"
#include "common/net/ByteReader.hpp"
#include "common/net/Protocol.hpp"
#include "common/net/Framing.hpp"

namespace agario::server {

class Session;

// Implemented by GameServer. Keeps Session free of any game knowledge.
class SessionListener {
public:
    virtual ~SessionListener() = default;

    // May throw net::ProtocolError; the session then disconnects the client.
    virtual void onTcpMessage(Session& session, net::TcpType type,
                              net::ByteReader& payload) = 0;

    // Called exactly once per session, when its connection is gone.
    virtual void onSessionClosed(Session& session) = 0;
};

// One TCP connection: length-prefixed framing in, a write queue out.
class Session : public std::enable_shared_from_this<Session> {
public:
    using Clock = std::chrono::steady_clock;

    Session(boost::asio::ip::tcp::socket socket, std::uint32_t id,
            SessionListener& listener);

    void start();

    void send(Buffer frame);            // queued; never blocks
    void sendThenClose(Buffer frame);   // flush this frame, then disconnect
    void close();                       // idempotent; listener is notified later

    // ---- identity and state (managed by GameServer) ----
    std::uint32_t id() const { return id_; }
    bool joined() const { return joined_; }
    const std::string& nickname() const { return nickname_; }
    std::uint32_t token() const { return token_; }
    void markJoined(std::string nickname, std::uint32_t token);

    bool udpBound() const { return udpBound_; }
    const boost::asio::ip::udp::endpoint& udpEndpoint() const { return udpEndpoint_; }
    void bindUdp(const boost::asio::ip::udp::endpoint& endpoint);
    void touchUdp() { lastUdpActivity_ = Clock::now(); }

    Clock::time_point connectedAt() const { return connectedAt_; }
    Clock::time_point lastUdpActivity() const { return lastUdpActivity_; }

private:
    void readHeader();
    void readBody(std::size_t length);
    void writeNext();
    void fail(const std::string& reason);   // close + notify listener once

    boost::asio::ip::tcp::socket socket_;
    SessionListener& listener_;
    std::uint32_t id_;

    std::array<std::uint8_t, net::kTcpLengthPrefixSize> header_{};
    std::vector<std::uint8_t> body_;

    std::deque<Buffer> queue_;
    std::size_t queuedBytes_ = 0;
    bool writing_ = false;
    bool closeWhenFlushed_ = false;
    bool closed_ = false;
    bool notified_ = false;

    bool joined_ = false;
    std::string nickname_;
    std::uint32_t token_ = 0;
    bool udpBound_ = false;
    boost::asio::ip::udp::endpoint udpEndpoint_;

    Clock::time_point connectedAt_;
    Clock::time_point lastUdpActivity_;
};

} // namespace agario::server


#endif //AGARIO_SESSION_HPP
