#ifndef AGARIO_SERVER_HPP
#define AGARIO_SERVER_HPP

#include <cstdint>

#include <boost/asio.hpp>

#include "GameServer.h"
#include "UdpChannel.h"

namespace agario::server {

    // Composition root: TCP acceptor + UDP channel + game, wired together.
    class Server {
    public:
        Server(boost::asio::io_context& io, std::uint16_t port);

    private:
        void accept();

        boost::asio::ip::tcp::acceptor acceptor_;
        UdpChannel udp_;
        GameServer game_;       // declared last: it uses udp_
    };

}  // namespace agario::server


#endif //AGARIO_SERVER_HPP
