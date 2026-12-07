#include <iostream>
#include <string>

#include "Game.h"
#include "common/net/Protocol.hpp"

// Usage: agario_client [nickname] [host] [port]
int main(int argc, char** argv) {
    try {
        std::string nickname = argc > 1 ? argv[1] : "Player";
        const std::string host = argc > 2 ? argv[2] : "127.0.0.1";
        const std::uint16_t port = argc > 3
            ? static_cast<std::uint16_t>(std::stoi(argv[3]))
            : agario::net::kDefaultPort;

        // The server enforces 16 bytes too. (This cut can split a multi-byte
        // UTF-8 character; the server rejects that name, which is acceptable.)
        if (nickname.size() > agario::net::kMaxNicknameBytes)
            nickname.resize(agario::net::kMaxNicknameBytes);

        agario::client::Game game(host, port, nickname);
        game.run();
    } catch (const std::exception& e) {
        std::cerr << "fatal: " << e.what() << "\n";
        return 1;
    }
    return 0;
}