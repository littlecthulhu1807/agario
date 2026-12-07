#ifndef AGARIO_UDPCHANNEL_H
#define AGARIO_UDPCHANNEL_H


#include <array>
#include <cstdint>
#include <functional>
#include <span>

#include <boost/asio.hpp>

#include "Buffer.hpp"

namespace agario::server {

    // The server's single UDP socket: receive loop plus send.
    class UdpChannel {
    public:
        using PacketHandler = std::function<void(const boost::asio::ip::udp::endpoint& from,
                                                 std::span<const std::uint8_t> data)>;

        UdpChannel(boost::asio::io_context& io, std::uint16_t port);

        void setHandler(PacketHandler handler) { handler_ = std::move(handler); }
        void start();
        void send(const boost::asio::ip::udp::endpoint& to, Buffer packet);

        std::uint16_t localPort() const;

    private:
        void receive();

        boost::asio::ip::udp::socket socket_;
        boost::asio::ip::udp::endpoint sender_;
        std::array<std::uint8_t, 2048> buffer_{};
        PacketHandler handler_;
    };

}


#endif //AGARIO_UDPCHANNEL_H
