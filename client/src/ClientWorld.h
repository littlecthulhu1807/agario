#ifndef AGARIO_CLIENTWORLD_H
#define AGARIO_CLIENTWORLD_H


#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "common/net/Messages.hpp"

namespace agario::client {

struct RenderCell {
    std::uint32_t playerId = 0;
    float x = 0.f, y = 0.f, mass = 0.f;
};

    struct LeaderboardEntry {
        std::uint32_t playerId = 0;
        std::string name;
        float mass = 0.f;
        unsigned rank = 0;          // 1 = biggest
        bool self = false;
    };

// Everything the client knows about the game, as told by the server.
// Pure data: no sockets, no SFML.
class ClientWorld {
public:
    // ---- updates from the network ----
    void onWelcome(const net::msg::Welcome& welcome);
    void onFoodInit(const net::msg::FoodInit& msg);
    void onFoodUpdate(const net::msg::FoodUpdate& msg);
    void onPlayerJoined(std::uint32_t id, const std::string& nickname);
    void onDied(std::uint32_t killerId, float finalMass);
    void onSnapshot(net::msg::Snapshot snapshot, double arrivalSeconds);
    void onRespawnRequested() { respawnRequested_ = true; }

    // ---- queries ----
    // Cells interpolated for the given time (same time base as arrivalSeconds).
    std::vector<RenderCell> sample(double renderTime) const;
    std::optional<RenderCell> latestSelf() const;   // newest snapshot, not delayed

    bool hasWelcome() const { return selfId_ != 0; }
    std::uint32_t selfId() const { return selfId_; }
    float worldWidth() const { return worldWidth_; }
    float worldHeight() const { return worldHeight_; }
    const std::unordered_map<std::uint32_t, net::msg::Food>& food() const { return food_; }
    std::string nameOf(std::uint32_t id) const;

    bool isDead() const { return dead_; }
    bool respawnRequested() const { return respawnRequested_; }
    std::uint32_t killerId() const { return killerId_; }
    float finalMass() const { return finalMass_; }

    // Top `maxEntries` cells by mass from the newest snapshot. If the local
    // player is alive but ranked lower, their entry is appended at the end.
    std::vector<LeaderboardEntry> leaderboard(std::size_t maxEntries) const;

private:
    struct TimedSnapshot {
        double arrival = 0.0;
        net::msg::Snapshot snapshot;
    };

    std::uint32_t selfId_ = 0;
    float worldWidth_ = 0.f, worldHeight_ = 0.f;

    std::unordered_map<std::uint32_t, std::string> names_;   // never erased, see .cpp
    std::unordered_map<std::uint32_t, net::msg::Food> food_;
    std::deque<TimedSnapshot> snapshots_;

    bool dead_ = false;
    bool respawnRequested_ = false;
    std::uint32_t killerId_ = 0;
    float finalMass_ = 0.f;
};

}


#endif //AGARIO_CLIENTWORLD_H
