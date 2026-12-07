#ifndef AGARIO_GAME_H
#define AGARIO_GAME_H


#include <cstdint>
#include <string>
#include <vector>

#include <SFML/Graphics.hpp>
#include <boost/asio.hpp>

#include "Camera.h"
#include "ClientWorld.h"
#include "NetworkClient.h"
#include "Renderer.h"

namespace agario::client {

    // Owns the window and the main loop, and wires model, network and renderer.
    class Game {
    public:
        Game(const std::string& host, std::uint16_t port, std::string nickname);
        void run();

    private:
        void handleEvents();
        void update(float dt);
        void sendInput(float dt);
        HudInfo makeHud() const;

        // Declaration order = construction order (and the reverse for destruction).
        boost::asio::io_context io_;
        ClientWorld world_;
        NetworkClient net_;
        sf::RenderWindow window_;
        Renderer renderer_;
        Camera camera_;

        std::vector<RenderCell> cells_;
        float inputTimer_ = 0.f;
        sf::Vector2f lastDir_{0.f, 0.f};
    };

}


#endif //AGARIO_GAME_H
