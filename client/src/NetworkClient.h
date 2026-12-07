#ifndef AGARIO_NETWORKCLIENT_H
#define AGARIO_NETWORKCLIENT_H


#include <array>
#include <chrono>
#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <vector>

#include <boost/asio.hpp>

#include "ClientWorld.h"
#include "common/net/Framing.hpp"

namespace agario::client {

enum class ConnectionState {
    Idle, Connecting, Handshaking, Binding, Playing, Rejected, Disconnected
};

// Non-blocking client networking. Drive it by calling io_context::poll()
// (and update()) once per frame. Received data goes straight into ClientWorld.
class NetworkClient {
public:
    NetworkClient(boost::asio::io_context& io, ClientWorld& world);
    ~NetworkClient();
    NetworkClient(const NetworkClient&) = delete;
    NetworkClient& operator=(const NetworkClient&) = delete;

    void connect(std::string host, std::uint16_t port, std::string nickname);
    void update();                                  // timeouts; call once per frame
    void sendInput(float dirX, float dirY);         // UDP; ignored unless Playing
    void sendRespawn();                             // TCP
    void disconnect();

    ConnectionState state() const { return state_; }
    const std::string& statusText() const { return status_; }

private:
    using Clock = std::chrono::steady_clock;

    void onConnected(const boost::asio::ip::tcp::endpoint& server);
    void readHeader();
    void readBody(std::size_t length);
    void handleFrame();
    void onWelcome(const net::msg::Welcome& welcome);

    void sendTcp(std::vector<std::uint8_t> frame);
    void writeNext();

    void receiveUdp();
    void handleUdp(std::size_t length);
    void sendUdp(std::vector<std::uint8_t> packet);
    void sendBind();
    void becomePlaying();

    void setState(ConnectionState state, std::string text);
    void fail(const std::string& reason);
    void closeSockets();

    ClientWorld& world_;
    boost::asio::ip::tcp::resolver resolver_;
    boost::asio::ip::tcp::socket tcp_;
    boost::asio::ip::udp::socket udp_;
    boost::asio::steady_timer bindTimer_;

    ConnectionState state_ = ConnectionState::Idle;
    std::string status_;
    std::string nickname_;

    // TCP
    std::array<std::uint8_t, net::kTcpLengthPrefixSize> header_{};
    std::vector<std::uint8_t> body_;
    std::deque<std::shared_ptr<std::vector<std::uint8_t>>> writeQueue_;
    bool writing_ = false;

    // UDP
    boost::asio::ip::address serverAddress_;
    boost::asio::ip::udp::endpoint udpServer_;
    boost::asio::ip::udp::endpoint udpSender_;
    std::array<std::uint8_t, 2048> udpBuf_{};
    std::uint32_t playerId_ = 0;
    std::uint32_t token_ = 0;
    std::uint32_t inputSeq_ = 0;            // first input sent has seq 1
    Clock::time_point bindStart_;
    Clock::time_point lastSnapshot_;
};

}


#endif //AGARIO_NETWORKCLIENT_H
