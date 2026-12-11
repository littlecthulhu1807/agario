#include "ClientWorld.h"

#include <algorithm>

namespace agario::client {

namespace {
constexpr std::size_t kMaxBufferedSnapshots = 32;   // ~2 s at 15 Hz
float lerp(float a, float b, float t) { return a + (b - a) * t; }
}

void ClientWorld::onWelcome(const net::msg::Welcome& w) {
    selfId_ = w.playerId;
    worldWidth_ = w.worldWidth;
    worldHeight_ = w.worldHeight;
    names_.clear();
    food_.clear();
    snapshots_.clear();
    dead_ = respawnRequested_ = false;
}

void ClientWorld::onFoodInit(const net::msg::FoodInit& msg) {
    food_.clear();
    for (const auto& f : msg.food) food_[f.id] = f;
}

void ClientWorld::onFoodUpdate(const net::msg::FoodUpdate& msg) {
    for (const std::uint32_t id : msg.eaten) food_.erase(id);
    for (const auto& f : msg.spawned) food_[f.id] = f;
}

// Names are intentionally kept after a player leaves: their cell can still be
// visible in the interpolation buffer for ~130 ms, and a killer's name must
// stay available for the death screen. Ids are never reused within a server run.
void ClientWorld::onPlayerJoined(std::uint32_t id, const std::string& nickname) {
    names_[id] = nickname;
}

void ClientWorld::onDied(std::uint32_t killerId, float finalMass) {
    dead_ = true;
    respawnRequested_ = false;
    killerId_ = killerId;
    finalMass_ = finalMass;
}

void ClientWorld::onSnapshot(net::msg::Snapshot snapshot, double arrivalSeconds) {
    // UDP can reorder: never go back in time.
    if (!snapshots_.empty() && snapshot.tick <= snapshots_.back().snapshot.tick) return;

    // Alive again? Only trust a snapshot that arrives after we asked to respawn.
    if (dead_ && respawnRequested_) {
        for (const auto& c : snapshot.cells) {
            if (c.playerId == selfId_) { dead_ = false; respawnRequested_ = false; break; }
        }
    }

    snapshots_.push_back({arrivalSeconds, std::move(snapshot)});
    while (snapshots_.size() > kMaxBufferedSnapshots) snapshots_.pop_front();
}

std::vector<RenderCell> ClientWorld::sample(double renderTime) const {
    std::vector<RenderCell> out;
    if (snapshots_.empty()) return out;

    const auto copyCells = [&out](const net::msg::Snapshot& s) {
        out.reserve(s.cells.size());
        for (const auto& c : s.cells) out.push_back({c.playerId, c.x, c.y, c.mass});
    };

    // Before the oldest / after the newest snapshot: hold, never extrapolate.
    if (snapshots_.size() == 1 || renderTime <= snapshots_.front().arrival) {
        copyCells(snapshots_.front().snapshot);
        return out;
    }
    if (renderTime >= snapshots_.back().arrival) {
        copyCells(snapshots_.back().snapshot);
        return out;
    }

    // First snapshot strictly after renderTime; the one before it brackets us.
    const auto next = std::upper_bound(
        snapshots_.begin(), snapshots_.end(), renderTime,
        [](double t, const TimedSnapshot& s) { return t < s.arrival; });
    const TimedSnapshot& a = *(next - 1);
    const TimedSnapshot& b = *next;
    const float t = static_cast<float>((renderTime - a.arrival) / (b.arrival - a.arrival));

    // Cells that exist in b are drawn. Ones also in a are interpolated; ones only
    // in b (just spawned) appear at their new position; ones only in a (just
    // eaten or left) vanish.
    for (const auto& cb : b.snapshot.cells) {
        RenderCell cell{cb.playerId, cb.x, cb.y, cb.mass};
        for (const auto& ca : a.snapshot.cells) {
            if (ca.playerId != cb.playerId) continue;
            cell.x = lerp(ca.x, cb.x, t);
            cell.y = lerp(ca.y, cb.y, t);
            cell.mass = lerp(ca.mass, cb.mass, t);
            break;
        }
        out.push_back(cell);
    }
    return out;
}

std::optional<RenderCell> ClientWorld::latestSelf() const {
    if (snapshots_.empty()) return std::nullopt;
    for (const auto& c : snapshots_.back().snapshot.cells)
        if (c.playerId == selfId_) return RenderCell{c.playerId, c.x, c.y, c.mass};
    return std::nullopt;
}

    std::vector<LeaderboardEntry> ClientWorld::leaderboard(std::size_t maxEntries) const {
    std::vector<LeaderboardEntry> out;
    if (snapshots_.empty()) return out;

    std::vector<const net::msg::CellState*> sorted;
    for (const auto& c : snapshots_.back().snapshot.cells) sorted.push_back(&c);

    std::sort(sorted.begin(), sorted.end(),
              [](const net::msg::CellState* a, const net::msg::CellState* b) {
                  if (a->mass != b->mass) return a->mass > b->mass;
                  return a->playerId < b->playerId;         // stable tie-break
              });

    for (std::size_t i = 0; i < sorted.size(); ++i) {
        const auto& c = *sorted[i];
        const bool self = c.playerId == selfId_;
        if (i >= maxEntries && !self) continue;
        out.push_back({c.playerId, nameOf(c.playerId), c.mass,
                       static_cast<unsigned>(i + 1), self});
    }
    return out;
}

std::string ClientWorld::nameOf(std::uint32_t id) const {
    const auto it = names_.find(id);
    return it == names_.end() ? "?" : it->second;
}

}
