#include "UdpChannel.h"

#include "common/net/Protocol.hpp"

namespace asio = boost::asio;
using asio::ip::udp;
using boost::system::error_code;

namespace agario::server {

    UdpChannel::UdpChannel(asio::io_context& io, std::uint16_t port)
        : socket_(io, udp::endpoint(udp::v4(), port)) {}

    std::uint16_t UdpChannel::localPort() const {
        return socket_.local_endpoint().port();
    }

    void UdpChannel::start() {
        receive();
    }

    void UdpChannel::receive() {
        socket_.async_receive_from(asio::buffer(buffer_), sender_,
            [this](error_code ec, std::size_t n) {
                if (ec == asio::error::operation_aborted) return;   // shutting down

                // Any other error (notably Windows' connection_reset after we sent
                // to a closed port) must NOT stop the loop. Just listen again.
                if (!ec && n <= net::kMaxUDPPacketSize && handler_)
                    handler_(sender_, std::span<const std::uint8_t>(buffer_.data(), n));

                receive();
            });
    }

    void UdpChannel::send(const udp::endpoint& to, Buffer packet) {
        // The packet is captured so it stays alive until the send completes.
        socket_.async_send_to(asio::buffer(*packet), to,
            [packet](error_code, std::size_t) {});   // UDP: failures are simply lost packets
    }

}
