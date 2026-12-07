#include <iostream>
#include <optional>

#include <SFML/Graphics.hpp>

#include "NetworkSmokeTest.hpp"
#include "common/net/Protocol.hpp"
#include "common/version.hpp"

int main() {
    std::cout << "agario client " << agario::version() << "\n";

    try {
        agario::client::networkSmokeTest("127.0.0.1", agario::net::kDefaultPort);
    } catch (const std::exception& e) {
        std::cerr << "network test failed: " << e.what() << "\n";
        // Carry on and open the window anyway.
    }

    sf::RenderWindow window(sf::VideoMode({1280u, 720u}), "Agar.io Clone");
    window.setFramerateLimit(60);

    sf::CircleShape cell(50.f);
    cell.setOrigin({50.f, 50.f});
    cell.setPosition({640.f, 360.f});
    cell.setFillColor(sf::Color(80, 200, 120));

    while (window.isOpen()) {
        while (const std::optional event = window.pollEvent()) {
            if (event->is<sf::Event::Closed>())
                window.close();
        }

        window.clear(sf::Color(20, 20, 30));
        window.draw(cell);
        window.display();
    }
    return 0;
}