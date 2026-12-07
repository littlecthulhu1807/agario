#include "World.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>

namespace agario::server {

World::World(GameConfig config, std::uint32_t seed)
    : config_(config), rng_(seed) {
    while (food_.size() < config_.foodTarget)
        spawnFood(randomPoint(0.f));
}

// ---- players ---------------------------------------------------------------

bool World::addPlayer(std::uint32_t id, std::string nickname) {
    if (players_.contains(id)) return false;

    Player p;
    p.id = id;
    p.nickname = std::move(nickname);
    p.mass = config_.startMass;
    p.peakMass = config_.startMass;
    p.alive = true;
    p.pos = pickSpawnPosition();       // computed before p joins the map
    players_.emplace(id, std::move(p));
    return true;
}

void World::removePlayer(std::uint32_t id) {
    players_.erase(id);
}

bool World::respawn(std::uint32_t id) {
    Player* p = find(id);
    if (!p || p->alive) return false;

    p->mass = config_.startMass;
    p->peakMass = config_.startMass;
    p->kills = 0;
    p->inputDir = {};
    p->pos = pickSpawnPosition();      // p is dead, so it doesn't count as an obstacle
    p->alive = true;
    return true;
}

void World::setInput(std::uint32_t id, std::uint32_t seq, float dirX, float dirY) {
    Player* p = find(id);
    if (!p) return;
    if (seq <= p->lastInputSeq) return;                         // stale / duplicate
    if (!std::isfinite(dirX) || !std::isfinite(dirY)) return;   // hostile input

    p->lastInputSeq = seq;
    const Vec2 d{dirX, dirY};
    const float len = d.length();
    p->inputDir = len > 1e-4f ? d * (1.f / len) : Vec2{};
}

const Player* World::find(std::uint32_t id) const {
    const auto it = players_.find(id);
    return it == players_.end() ? nullptr : &it->second;
}

Player* World::find(std::uint32_t id) {
    const auto it = players_.find(id);
    return it == players_.end() ? nullptr : &it->second;
}

// ---- food ------------------------------------------------------------------

std::uint32_t World::spawnFood(Vec2 pos) {
    food_.push_back(Food{nextFoodId_, pos});
    return nextFoodId_++;
}

// ---- simulation ------------------------------------------------------------

TickEvents World::tick(float dt) {
    TickEvents events;
    movePlayers(dt);
    eatFood(events);
    eatPlayers(events);
    topUpFood(events);
    ++tickCount_;
    return events;
}

void World::movePlayers(float dt) {
    const float halfMin = 0.5f * std::min(config_.worldWidth, config_.worldHeight);

    for (auto& kv : players_) {
        Player& p = kv.second;
        if (!p.alive) continue;

        p.pos += p.inputDir * (speedForMass(p.mass, config_) * dt);

        // Keep the whole cell inside the arena.
        const float r = std::min(radiusForMass(p.mass, config_), halfMin);
        p.pos.x = std::clamp(p.pos.x, r, config_.worldWidth - r);
        p.pos.y = std::clamp(p.pos.y, r, config_.worldHeight - r);
    }
}

void World::eatFood(TickEvents& events) {
    for (auto& kv : players_) {
        Player& p = kv.second;
        if (!p.alive) continue;

        const float r = radiusForMass(p.mass, config_);
        const float r2 = r * r;

        for (std::size_t i = 0; i < food_.size();) {
            if ((food_[i].pos - p.pos).lengthSquared() < r2) {
                events.foodEaten.push_back(food_[i].id);
                food_[i] = food_.back();        // swap-and-pop: order doesn't matter
                food_.pop_back();
                p.mass += config_.foodMass;
            } else {
                ++i;
            }
        }
        p.peakMass = std::max(p.peakMass, p.mass);
    }
}

void World::eatPlayers(TickEvents& events) {
    for (auto a = players_.begin(); a != players_.end(); ++a) {
        for (auto b = std::next(a); b != players_.end(); ++b) {
            Player& pa = a->second;
            Player& pb = b->second;
            if (!pa.alive || !pb.alive) continue;

            if (!tryEat(pa, pb, events))
                tryEat(pb, pa, events);
        }
    }
}

bool World::tryEat(Player& eater, Player& victim, TickEvents& events) {
    if (eater.mass < victim.mass * config_.eatRatio) return false;

    const float r = radiusForMass(eater.mass, config_);
    if ((eater.pos - victim.pos).lengthSquared() >= r * r) return false;

    events.deaths.push_back({victim.id, eater.id, victim.mass});
    eater.mass += victim.mass;
    eater.peakMass = std::max(eater.peakMass, eater.mass);
    ++eater.kills;
    victim.alive = false;
    victim.inputDir = {};
    return true;
}

void World::topUpFood(TickEvents& events) {
    std::size_t spawned = 0;
    while (food_.size() < config_.foodTarget && spawned < config_.maxFoodSpawnPerTick) {
        spawnFood(randomPoint(0.f));
        events.foodSpawned.push_back(food_.back());
        ++spawned;
    }
}

// ---- helpers ---------------------------------------------------------------

Vec2 World::randomPoint(float margin) {
    std::uniform_real_distribution<float> dx(margin, config_.worldWidth - margin);
    std::uniform_real_distribution<float> dy(margin, config_.worldHeight - margin);
    return {dx(rng_), dy(rng_)};
}

Vec2 World::pickSpawnPosition() {
    const float margin = radiusForMass(config_.startMass, config_) * 2.f;

    const auto nearestPlayerDistSq = [this](Vec2 point) {
        float best = std::numeric_limits<float>::max();
        for (const auto& kv : players_) {
            if (!kv.second.alive) continue;
            best = std::min(best, (kv.second.pos - point).lengthSquared());
        }
        return best;
    };

    Vec2 bestPoint = randomPoint(margin);
    float bestDist = nearestPlayerDistSq(bestPoint);
    for (int i = 1; i < config_.spawnCandidates; ++i) {
        const Vec2 candidate = randomPoint(margin);
        const float d = nearestPlayerDistSq(candidate);
        if (d > bestDist) { bestPoint = candidate; bestDist = d; }
    }
    return bestPoint;
}

}
