#ifndef AGARIO_SERVER_HPP
#define AGARIO_SERVER_HPP

#include <cstdint>

#include <chrono>
#include <cstdint>
#include <optional>

#include <boost/asio.hpp>

#include "GameServer.h"
#include "UdpChannel.h"
#include "db/DbWorker.h"

namespace agario::server {

    // Composition root: TCP acceptor + UDP channel + database + game, wired together.
    class Server {
    public:
        Server(boost::asio::io_context& io, std::uint16_t port);

    private:
        void accept();
        void checkDatabase();                   // health check, repeats every 15 s

        boost::asio::ip::tcp::acceptor acceptor_;
        UdpChannel udp_;
        DbWorker db_;                           // used by game_ from step 9c on
        boost::asio::steady_timer dbTimer_;
        std::optional<bool> dbOk_;              // last reported state; empty = never reported
        GameServer game_;                       // declared last: it uses udp_ (and db_ later)
    };

}


#endif //AGARIO_SERVER_HPP
