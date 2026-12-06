#ifndef AGARIO_SESSION_HPP
#define AGARIO_SESSION_HPP

#include <cstdint>
#include <memory>
#include <string>

#include <boost/asio.hpp>

namespace agario::server {

    // One connected TCP client. Owned via shared_ptr so it stays alive for as
    // long as an async operation still refers to it.
    class Session : public std::enable_shared_from_this<Session> {
    public:
        Session(boost::asio::ip::tcp::socket socket, std::uint32_t id);

        void start();

    private:
        void readLine();
        void handleLine(const std::string& line);
        void send(std::string message);

        boost::asio::ip::tcp::socket socket_;
        boost::asio::streambuf buffer_;
        std::uint32_t id_;
    };

}  // namespace agario::server


#endif //AGARIO_SESSION_HPP
