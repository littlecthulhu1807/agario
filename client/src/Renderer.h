#ifndef AGARIO_RENDERER_H
#define AGARIO_RENDERER_H


#include <string>
#include <vector>

#include <SFML/Graphics.hpp>

#include "ClientWorld.h"

namespace agario::client {

    // Everything the HUD layer needs, prepared by Game.
    struct HudInfo {
        std::string status;             // non-empty: show only this (connecting, errors)
        float mass = 0.f;
        bool dead = false;
        bool respawnPending = false;
        std::string killerName;
        float finalMass = 0.f;
        std::vector<LeaderboardEntry> leaderboard;
    };

    // Draws a ClientWorld. Knows nothing about networking.
    class Renderer {
    public:
        explicit Renderer(sf::RenderWindow& window);
        Renderer(const Renderer&) = delete;             // text_ points into font_
        Renderer& operator=(const Renderer&) = delete;

        void draw(const ClientWorld& world, const sf::View& worldView,
                  const std::vector<RenderCell>& cells, const HudInfo& hud);

    private:
        enum class Anchor {Center, BottomLeft, TopLeft, TopRight };

        void drawArena(const ClientWorld& world, const sf::FloatRect& visible);
        void drawFood(const ClientWorld& world, const sf::FloatRect& visible);
        void drawCells(const ClientWorld& world, const std::vector<RenderCell>& cells,
                       const sf::FloatRect& visible);
        void drawHud(const HudInfo& hud);
        void drawLeaderboard(const std::vector<LeaderboardEntry>& entries);
        void drawText(const std::string& str, sf::Vector2f pos, unsigned size,
                      sf::Color color, float scale = 1.f, Anchor anchor = Anchor::Center);

        sf::RenderWindow& window_;
        sf::Font font_;                 // must be declared before text_
        sf::Text text_;
        sf::VertexArray grid_;
        sf::RectangleShape arenaShape_;
        sf::CircleShape foodShape_;
        sf::CircleShape cellShape_;
    };

}


#endif //AGARIO_RENDERER_H
