#include "NetworkSmokeTest.hpp"

#include <array>
#include <iostream>

#include <boost/asio.hpp>

namespace asio = boost::asio;
using asio::ip::tcp;
using asio::ip::udp;

namespace agario::client {

    void networkSmokeTest(const std::string& host, std::uint16_t port) {
        asio::io_context io;
        const std::string service = std::to_string(port);

        // --- TCP handshake ---
        tcp::socket tcpSock(io);
        asio::connect(tcpSock, tcp::resolver(io).resolve(host, service));

        asio::write(tcpSock, asio::buffer(std::string("HELLO\n")));

        asio::streambuf buf;
        asio::read_until(tcpSock, buf, '\n');
        std::istream is(&buf);
        std::string line;
        std::getline(is, line);
        std::cout << "[tcp] server said: " << line << "\n";

        const std::string id = line.substr(line.find(' ') + 1);   // "WELCOME <id>"

        // --- UDP echo ---
        udp::socket udpSock(io, udp::v4());
        const udp::endpoint server =
            udp::resolver(io).resolve(udp::v4(), host, service).begin()->endpoint();

        const std::string hello = "UDP " + id;
        udpSock.send_to(asio::buffer(hello), server);

        // Blocks forever if the datagram is lost. Fine on localhost, but
        // remember: UDP gives no delivery guarantee.
        std::array<char, 512> reply{};
        udp::endpoint from;
        const std::size_t n = udpSock.receive_from(asio::buffer(reply), from);
        std::cout << "[udp] server said: " << std::string(reply.data(), n) << "\n";
    }

}  // namespace agario::client
