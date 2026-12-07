#ifndef AGARIO_WORLD_H
#define AGARIO_WORLD_H


#include <cstdint>
#include <map>
#include <random>
#include <string>
#include <vector>

#include "Food.hpp"
#include "GameConfig.h"
#include "Player.hpp"
#include "TickEvents.hpp"

namespace agario::server {

    // The complete game simulation. Single-threaded, no networking.
    class World {
    public:
        explicit World(GameConfig config = {},
                       std::uint32_t seed = std::random_device{}());

        // Returns false if the id is already in use. The caller (network layer)
        // enforces the maximum player count.
        bool addPlayer(std::uint32_t id, std::string nickname);
        void removePlayer(std::uint32_t id);

        // Revives a dead player. Returns false if unknown or already alive.
        bool respawn(std::uint32_t id);

        // Direction is normalized here; stale or non-finite input is ignored.
        void setInput(std::uint32_t id, std::uint32_t seq, float dirX, float dirY);

        // Adds one food item and returns its id.
        std::uint32_t spawnFood(Vec2 pos);

        // Advances the simulation by dt seconds.
        TickEvents tick(float dt);

        const Player* find(std::uint32_t id) const;
        Player* find(std::uint32_t id);     // mutable: for tests and admin tools only
        const std::map<std::uint32_t, Player>& players() const { return players_; }
        const std::vector<Food>& food() const { return food_; }
        const GameConfig& config() const { return config_; }
        std::uint32_t tickCount() const { return tickCount_; }

    private:
        void movePlayers(float dt);
        void eatFood(TickEvents& events);
        void eatPlayers(TickEvents& events);
        bool tryEat(Player& eater, Player& victim, TickEvents& events);
        void topUpFood(TickEvents& events);

        Vec2 randomPoint(float margin);
        Vec2 pickSpawnPosition();

        GameConfig config_;
        std::mt19937 rng_;
        std::map<std::uint32_t, Player> players_;
        std::vector<Food> food_;
        std::uint32_t nextFoodId_ = 1;
        std::uint32_t tickCount_ = 0;
    };

}


#endif //AGARIO_WORLD_H
