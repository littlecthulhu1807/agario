#ifndef AGARIO_SERVER_HPP
#define AGARIO_SERVER_HPP

#include <array>
#include <cstdint>

#include <boost/asio.hpp>

namespace agario::server {

    // Owns the TCP acceptor and the UDP socket, and hands out session ids.
    class Server {
    public:
        Server(boost::asio::io_context& io, std::uint16_t port);

    private:
        void accept();
        void receiveUdp();

        boost::asio::ip::tcp::acceptor acceptor_;
        boost::asio::ip::udp::socket udp_;
        boost::asio::ip::udp::endpoint udpSender_;
        std::array<char, 1024> udpBuf_{};
        std::uint32_t nextId_ = 1;
    };

}  // namespace agario::server


#endif //AGARIO_SERVER_HPP
