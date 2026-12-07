#include <csignal>
#include <iostream>
#include <string>

#include <boost/asio.hpp>

#include "Server.hpp"
#include "common/net/Protocol.hpp"
#include "common/version.hpp"

namespace asio = boost::asio;
using boost::system::error_code;

int main(int argc, char** argv) {
    const std::uint16_t port = argc > 1
        ? static_cast<std::uint16_t>(std::stoi(argv[1]))
        : agario::net::kDefaultPort;

    try {
        std::cout << "agario server " << agario::version()
                  << " listening on port " << port << " (TCP+UDP)\n";

        asio::io_context io;
        agario::server::Server server(io, port);

        // Ctrl+C: stop the event loop cleanly instead of killing the process.
        asio::signal_set signals(io, SIGINT, SIGTERM);
        signals.async_wait([&](error_code, int) { io.stop(); });

        io.run();                     // blocks; all handlers run on this thread
    } catch (const std::exception& e) {
        std::cerr << "fatal: " << e.what() << "\n";
        return 1;
    }
    std::cout << "server stopped\n";
    return 0;
}