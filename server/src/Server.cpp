#include "Server.hpp"

namespace asio = boost::asio;
using asio::ip::tcp;
using boost::system::error_code;

namespace agario::server {

    Server::Server(asio::io_context& io, std::uint16_t port)
        : acceptor_(io, tcp::endpoint(tcp::v4(), port)),
          udp_(io, port),
          game_(io, udp_) {
        game_.start();
        accept();
    }

    void Server::accept() {
        acceptor_.async_accept([this](error_code ec, tcp::socket socket) {
            if (ec == asio::error::operation_aborted) return;
            if (!ec) game_.onConnection(std::move(socket));
            accept();
        });
    }

}  // namespace agario::server

