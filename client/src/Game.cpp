#include "Game.h"

#include <algorithm>
#include <optional>

#include "TimeUtil.h"
#include "common/Rules.hpp"
#include "common/net/Protocol.hpp"

namespace agario::client {

namespace {
// Render two snapshot intervals in the past, so there is always a pair to blend.
constexpr double kInterpolationDelay = 2.0 / net::kSnapshotRate;
constexpr float kInputInterval = 1.f / net::kTickRate;
constexpr float kMouseDeadZone = 4.f;       // pixels around the window centre
}

Game::Game(const std::string& host, std::uint16_t port, std::string nickname)
    : net_(io_, world_),
      window_(sf::VideoMode({1280u, 720u}), "Agar.io Clone"),
      renderer_(window_) {
    window_.setFramerateLimit(60);
    net_.connect(host, port, std::move(nickname));
}

void Game::run() {
    sf::Clock clock;
    while (window_.isOpen()) {
        const float dt = std::min(clock.restart().asSeconds(), 0.1f);

        handleEvents();

        io_.restart();      // poll() stops the context when it runs out of work;
        io_.poll();         // restart() makes sure the next frame works again
        net_.update();

        update(dt);
        renderer_.draw(world_, camera_.view(window_.getSize()), cells_, makeHud());
    }
    net_.disconnect();      // closes the TCP connection so the server sees us leave
}

void Game::handleEvents() {
    while (const std::optional event = window_.pollEvent()) {
        if (event->is<sf::Event::Closed>()) {
            window_.close();
        } else if (const auto* key = event->getIf<sf::Event::KeyPressed>()) {
            if (key->code == sf::Keyboard::Key::Escape) {
                window_.close();
            } else if ((key->code == sf::Keyboard::Key::Space ||
                        key->code == sf::Keyboard::Key::Enter) &&
                       world_.isDead() && !world_.respawnRequested()) {
                net_.sendRespawn();
            }
        }
    }
}

void Game::update(float dt) {
    cells_ = world_.sample(nowSeconds() - kInterpolationDelay);

    // Big cells are drawn last, i.e. on top.
    std::sort(cells_.begin(), cells_.end(),
              [](const RenderCell& a, const RenderCell& b) { return a.mass < b.mass; });

    std::optional<sf::Vector2f> selfPos;
    float selfRadius = 0.f;
    for (const RenderCell& c : cells_) {
        if (c.playerId != world_.selfId()) continue;
        selfPos = sf::Vector2f(c.x, c.y);
        selfRadius = radiusForMass(c.mass);
        break;
    }
    camera_.update(dt, selfPos, selfRadius);

    sendInput(dt);
}

void Game::sendInput(float dt) {
    inputTimer_ += dt;
    if (inputTimer_ < kInputInterval) return;
    inputTimer_ = std::min(inputTimer_ - kInputInterval, kInputInterval);

    // Always send, even when the mouse is still: the server treats UDP silence
    // as a dead client. Without focus we simply repeat the last direction.
    if (window_.hasFocus()) {
        const sf::Vector2f mouse(sf::Mouse::getPosition(window_));
        const sf::Vector2f centre = sf::Vector2f(window_.getSize()) * 0.5f;
        const sf::Vector2f d = mouse - centre;
        lastDir_ = d.length() < kMouseDeadZone ? sf::Vector2f(0.f, 0.f) : d;
    }
    net_.sendInput(lastDir_.x, lastDir_.y);
}

HudInfo Game::makeHud() const {
    HudInfo hud;
    if (net_.state() != ConnectionState::Playing) {
        hud.status = net_.statusText();
        return hud;
    }
    if (const auto self = world_.latestSelf()) hud.mass = self->mass;
    hud.dead = world_.isDead();
    hud.leaderboard = world_.leaderboard(10);
    if (hud.dead) {
        hud.mass = world_.finalMass();
        hud.finalMass = world_.finalMass();
        hud.killerName = world_.nameOf(world_.killerId());
        hud.respawnPending = world_.respawnRequested();
    }
    return hud;
}

}
