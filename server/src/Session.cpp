#include "Session.hpp"

#include <iostream>
#include <istream>

namespace asio = boost::asio;
using boost::system::error_code;

namespace agario::server {

    Session::Session(asio::ip::tcp::socket socket, std::uint32_t id)
        : socket_(std::move(socket)), id_(id) {}

    void Session::start() {
        readLine();
    }

    void Session::readLine() {
        auto self = shared_from_this();   // keeps *this alive until the handler runs
        asio::async_read_until(socket_, buffer_, '\n',
            [this, self](error_code ec, std::size_t) {
                if (ec) {
                    std::cout << "[tcp] session " << id_ << " closed: "
                              << ec.message() << "\n";
                    return;               // no new async op -> self dies -> socket closes
                }
                std::istream is(&buffer_);
                std::string line;
                std::getline(is, line);
                handleLine(line);
                readLine();               // re-arm: wait for the next line
            });
    }

    void Session::handleLine(const std::string& line) {
        std::cout << "[tcp] session " << id_ << " sent: " << line << "\n";
        if (line == "HELLO")
            send("WELCOME " + std::to_string(id_) + "\n");
    }

    // NOTE: only one async_write may be in flight at a time. Fine for now
    // (one reply per request); the real protocol adds a send queue.
    void Session::send(std::string message) {
        auto self = shared_from_this();
        auto data = std::make_shared<std::string>(std::move(message));
        asio::async_write(socket_, asio::buffer(*data),
            [self, data](error_code ec, std::size_t) {
                if (ec) std::cout << "[tcp] write failed: " << ec.message() << "\n";
            });
    }

}  // namespace agario::server
