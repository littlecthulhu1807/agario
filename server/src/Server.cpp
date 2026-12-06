#include "Server.hpp"

#include <iostream>
#include <memory>
#include <string>

#include "Session.hpp"

namespace asio = boost::asio;
using asio::ip::tcp;
using asio::ip::udp;
using boost::system::error_code;

namespace agario::server {

    Server::Server(asio::io_context& io, std::uint16_t port)
        : acceptor_(io, tcp::endpoint(tcp::v4(), port)),
          udp_(io, udp::endpoint(udp::v4(), port)) {
        accept();
        receiveUdp();
    }

    void Server::accept() {
        acceptor_.async_accept([this](error_code ec, tcp::socket socket) {
            if (!ec) {
                const auto id = nextId_++;
                std::cout << "[tcp] client connected, session " << id << "\n";
                std::make_shared<Session>(std::move(socket), id)->start();
            }
            accept();                     // keep accepting
        });
    }

    void Server::receiveUdp() {
        udp_.async_receive_from(asio::buffer(udpBuf_), udpSender_,
            [this](error_code ec, std::size_t n) {
                if (!ec) {
                    const udp::endpoint from = udpSender_;   // copy: next receive overwrites it
                    const std::string msg(udpBuf_.data(), n);
                    std::cout << "[udp] from " << from << ": " << msg << "\n";

                    auto reply = std::make_shared<std::string>("ECHO " + msg);
                    udp_.async_send_to(asio::buffer(*reply), from,
                        [reply](error_code, std::size_t) {});
                }
                receiveUdp();
            });
    }

}  // namespace agario::server

