#include "Renderer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <stdexcept>

#include "common/Rules.hpp"

namespace agario::client {

namespace {

sf::Font loadFont() {
    const std::vector<std::filesystem::path> candidates = {
        "assets/font.ttf", "font.ttf",                                  // our own, if present
        "C:/Windows/Fonts/segoeui.ttf", "C:/Windows/Fonts/arial.ttf",   // Windows
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",              // Linux
        "/usr/share/fonts/TTF/DejaVuSans.ttf",
        "/usr/share/fonts/dejavu/DejaVuSans.ttf",
        "/System/Library/Fonts/Helvetica.ttc",                          // macOS
        "/Library/Fonts/Arial.ttf",
    };
    for (const auto& path : candidates) {
        sf::Font font;
        if (std::filesystem::exists(path) && font.openFromFile(path)) return font;
    }
    throw std::runtime_error(
        "No usable font found. Put a TrueType font at assets/font.ttf "
        "(next to the working directory) and try again.");
}

// Distinct, stable colour per player id (golden-ratio hue steps).
sf::Color colorForId(std::uint32_t id) {
    const float h = std::fmod(static_cast<float>(id) * 0.61803398875f, 1.f) * 6.f;
    const float s = 0.65f, v = 0.95f;
    const int i = static_cast<int>(h);
    const float f = h - static_cast<float>(i);
    const float p = v * (1.f - s), q = v * (1.f - s * f), t = v * (1.f - s * (1.f - f));
    float r = v, g = t, b = p;
    switch (i % 6) {
    case 0: r = v; g = t; b = p; break;
    case 1: r = q; g = v; b = p; break;
    case 2: r = p; g = v; b = t; break;
    case 3: r = p; g = q; b = v; break;
    case 4: r = t; g = p; b = v; break;
    default: r = v; g = p; b = q; break;
    }
    return sf::Color(static_cast<std::uint8_t>(r * 255), static_cast<std::uint8_t>(g * 255),
                     static_cast<std::uint8_t>(b * 255));
}

sf::Color darker(sf::Color c) {
    return sf::Color(static_cast<std::uint8_t>(c.r * 0.7f), static_cast<std::uint8_t>(c.g * 0.7f),
                     static_cast<std::uint8_t>(c.b * 0.7f));
}

bool intersectsCircle(const sf::FloatRect& r, float x, float y, float radius) {
    return x + radius >= r.position.x && x - radius <= r.position.x + r.size.x &&
           y + radius >= r.position.y && y - radius <= r.position.y + r.size.y;
}

}  // namespace

Renderer::Renderer(sf::RenderWindow& window)
    : window_(window),
      font_(loadFont()),
      text_(font_, "", 32),
      grid_(sf::PrimitiveType::Lines),
      foodShape_(radiusForMass(1.f), 10),
      cellShape_(1.f, 64) {
    const float fr = radiusForMass(1.f);
    foodShape_.setOrigin({fr, fr});
}

void Renderer::draw(const ClientWorld& world, const sf::View& worldView,
                    const std::vector<RenderCell>& cells, const HudInfo& hud) {
    window_.clear(sf::Color(10, 10, 14));

    if (world.hasWelcome()) {
        window_.setView(worldView);
        const sf::Vector2f c = worldView.getCenter(), s = worldView.getSize();
        const sf::FloatRect visible({c.x - s.x / 2.f, c.y - s.y / 2.f}, s);

        drawArena(world, visible);
        drawFood(world, visible);
        drawCells(world, cells, visible);
    }

    // HUD in plain pixel coordinates (our own view, so window resizes are safe).
    window_.setView(sf::View(sf::FloatRect({0.f, 0.f}, sf::Vector2f(window_.getSize()))));
    drawHud(hud);

    window_.display();
}

void Renderer::drawArena(const ClientWorld& world, const sf::FloatRect& v) {
    const float w = world.worldWidth(), h = world.worldHeight();

    arenaShape_.setSize({w, h});
    arenaShape_.setFillColor(sf::Color(24, 24, 34));
    arenaShape_.setOutlineColor(sf::Color(190, 60, 60));
    arenaShape_.setOutlineThickness(10.f);
    window_.draw(arenaShape_);

    constexpr float step = 100.f;
    const float x0 = std::max(0.f, v.position.x), x1 = std::min(w, v.position.x + v.size.x);
    const float y0 = std::max(0.f, v.position.y), y1 = std::min(h, v.position.y + v.size.y);
    if (x0 >= x1 || y0 >= y1) return;

    grid_.clear();
    const sf::Color line(44, 44, 60);
    for (float x = std::ceil(x0 / step) * step; x <= x1; x += step) {
        grid_.append(sf::Vertex{{x, y0}, line});
        grid_.append(sf::Vertex{{x, y1}, line});
    }
    for (float y = std::ceil(y0 / step) * step; y <= y1; y += step) {
        grid_.append(sf::Vertex{{x0, y}, line});
        grid_.append(sf::Vertex{{x1, y}, line});
    }
    window_.draw(grid_);
}

void Renderer::drawFood(const ClientWorld& world, const sf::FloatRect& visible) {
    static const std::array<sf::Color, 6> palette = {
        sf::Color(240, 120, 120), sf::Color(240, 200, 100), sf::Color(130, 220, 130),
        sf::Color(100, 200, 230), sf::Color(150, 140, 240), sf::Color(230, 130, 210)};
    const float r = radiusForMass(1.f);

    for (const auto& [id, f] : world.food()) {
        if (!intersectsCircle(visible, f.x, f.y, r)) continue;
        foodShape_.setPosition({f.x, f.y});
        foodShape_.setFillColor(palette[id % palette.size()]);
        window_.draw(foodShape_);
    }
}

void Renderer::drawCells(const ClientWorld& world, const std::vector<RenderCell>& cells,
                         const sf::FloatRect& visible) {
    for (const RenderCell& c : cells) {
        const float r = radiusForMass(c.mass);
        if (!intersectsCircle(visible, c.x, c.y, r)) continue;

        const sf::Color fill = colorForId(c.playerId);
        const bool self = c.playerId == world.selfId();

        cellShape_.setRadius(r);
        cellShape_.setOrigin({r, r});
        cellShape_.setPosition({c.x, c.y});
        cellShape_.setFillColor(fill);
        cellShape_.setOutlineColor(self ? sf::Color::White : darker(fill));
        cellShape_.setOutlineThickness(-std::max(2.f, r * 0.06f));   // inward: keeps the
        window_.draw(cellShape_);                                    // server's radius exact

        drawText(world.nameOf(c.playerId), {c.x, c.y}, 32, sf::Color::White,
                 std::max(0.3f, r / 50.f));
    }
}

void Renderer::drawHud(const HudInfo& hud) {
    const sf::Vector2f size(window_.getSize());

    if (!hud.status.empty()) {
        drawText(hud.status, size * 0.5f, 28, sf::Color::White);
        return;
    }

    drawLeaderboard(hud.leaderboard);

    drawText("Mass: " + std::to_string(static_cast<int>(hud.mass)),
             {16.f, size.y - 16.f}, 26, sf::Color::White, 1.f, Anchor::BottomLeft);

    if (hud.dead) {
        sf::RectangleShape dim(size);
        dim.setFillColor(sf::Color(0, 0, 0, 150));
        window_.draw(dim);

        const float cx = size.x / 2.f, cy = size.y / 2.f;
        drawText("You were eaten by " + hud.killerName, {cx, cy - 50.f}, 40, sf::Color::White);
        drawText("Final mass: " + std::to_string(static_cast<int>(hud.finalMass)),
                 {cx, cy}, 28, sf::Color(220, 220, 220));
        drawText(hud.respawnPending ? "Respawning..." : "Press SPACE to respawn",
                 {cx, cy + 50.f}, 28, sf::Color(240, 200, 100));
    }
}

void Renderer::drawText(const std::string& str, sf::Vector2f pos, unsigned size,
                        sf::Color color, float scale, Anchor anchor) {
    text_.setString(sf::String::fromUtf8(str.begin(), str.end()));
    text_.setCharacterSize(size);
    text_.setFillColor(color);
    text_.setOutlineColor(sf::Color::Black);
    text_.setOutlineThickness(2.f);
    text_.setScale({scale, scale});

    const sf::FloatRect b = text_.getLocalBounds();
    switch (anchor) {
        case Anchor::Center:
            text_.setOrigin({b.position.x + b.size.x / 2.f, b.position.y + b.size.y / 2.f});
            break;
        case Anchor::BottomLeft:
            text_.setOrigin({b.position.x, b.position.y + b.size.y});
            break;
        case Anchor::TopLeft:
            text_.setOrigin({b.position.x, b.position.y});
            break;
        case Anchor::TopRight:
            text_.setOrigin({b.position.x + b.size.x, b.position.y});
            break;
    }
    text_.setPosition(pos);
    window_.draw(text_);
}

    void Renderer::drawLeaderboard(const std::vector<LeaderboardEntry>& entries) {
    if (entries.empty()) return;

    constexpr float width = 240.f, margin = 16.f, pad = 12.f;
    constexpr float headerH = 36.f, rowH = 24.f;

    const float x = static_cast<float>(window_.getSize().x) - margin - width;
    const float height = headerH + rowH * static_cast<float>(entries.size()) + pad / 2.f;

    sf::RectangleShape panel({width, height});
    panel.setPosition({x, margin});
    panel.setFillColor(sf::Color(0, 0, 0, 110));
    window_.draw(panel);

    drawText("Leaderboard", {x + width / 2.f, margin + headerH / 2.f}, 20, sf::Color::White);

    for (std::size_t i = 0; i < entries.size(); ++i) {
        const LeaderboardEntry& e = entries[i];
        const float y = margin + headerH + rowH * static_cast<float>(i);
        const sf::Color color = e.self ? sf::Color(240, 200, 100) : sf::Color::White;

        drawText(std::to_string(e.rank) + ". " + e.name, {x + pad, y}, 17, color,
                 1.f, Anchor::TopLeft);
        drawText(std::to_string(static_cast<int>(e.mass)), {x + width - pad, y}, 17, color,
                 1.f, Anchor::TopRight);
    }
}

}
