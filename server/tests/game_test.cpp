#include <cmath>
#include <cstdio>
#include <set>

#include "game/World.hpp"

using namespace agario::server;

static int failures = 0;
#define CHECK(cond)                                                      \
    do {                                                                 \
        if (!(cond)) {                                                   \
            std::printf("FAIL line %d: %s\n", __LINE__, #cond);          \
            ++failures;                                                  \
        }                                                                \
    } while (0)

static bool near(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) < eps; }

// 1000x1000 arena with no random food, so tests control exactly what exists.
static GameConfig emptyArena() {
    GameConfig c;
    c.worldWidth = c.worldHeight = 1000.f;
    c.foodTarget = 0;
    return c;
}

static Player& place(World& w, std::uint32_t id, Vec2 pos, float mass) {
    w.addPlayer(id, "p" + std::to_string(id));
    Player* p = w.find(id);
    p->pos = pos;
    p->mass = mass;
    p->peakMass = mass;
    return *p;
}

int main() {
    const float dt = 1.f / 30.f;

    // 1. Initial food: target count, unique ids.
    {
        World w({}, 1);
        CHECK(w.food().size() == 800);
        std::set<std::uint32_t> ids;
        for (const Food& f : w.food()) ids.insert(f.id);
        CHECK(ids.size() == 800);
    }

    // 2. Players: duplicate id rejected, start state correct.
    {
        World w(emptyArena(), 1);
        CHECK(w.addPlayer(1, "a"));
        CHECK(!w.addPlayer(1, "again"));
        CHECK(w.find(1)->alive && w.find(1)->mass == 10.f);
        w.removePlayer(1);
        CHECK(w.find(1) == nullptr);
    }

    // 3. Movement: normalized direction, speed from mass.
    {
        World w(emptyArena(), 1);
        place(w, 1, {500.f, 500.f}, 10.f);
        w.setInput(1, 1, 3.f, 4.f);                 // length 5 -> (0.6, 0.8)
        w.tick(dt);
        const float step = speedForMass(10.f, w.config()) * dt;
        CHECK(near(w.find(1)->pos.x, 500.f + 0.6f * step));
        CHECK(near(w.find(1)->pos.y, 500.f + 0.8f * step));
    }

    // 4. Input validation: stale seq and NaN are ignored.
    {
        World w(emptyArena(), 1);
        place(w, 1, {500.f, 500.f}, 10.f);
        w.setInput(1, 5, 1.f, 0.f);
        w.setInput(1, 3, 0.f, 1.f);                  // older -> ignored
        CHECK(w.find(1)->inputDir.x == 1.f && w.find(1)->inputDir.y == 0.f);
        w.setInput(1, 9, NAN, 0.f);                  // non-finite -> ignored
        CHECK(w.find(1)->lastInputSeq == 5);
        w.setInput(1, 10, 0.f, 0.f);                 // zero vector -> stand still
        CHECK(w.find(1)->inputDir.length() == 0.f);
    }

    // 5. Bigger cells are slower, but never below the minimum.
    {
        const GameConfig c;
        CHECK(speedForMass(10.f, c) > speedForMass(100.f, c));
        CHECK(speedForMass(100.f, c) > speedForMass(1000.f, c));
        CHECK(speedForMass(1e12f, c) >= c.speedMin);
    }

    // 6. Eating food.
    {
        World w(emptyArena(), 1);
        place(w, 1, {500.f, 500.f}, 10.f);
        const std::uint32_t foodId = w.spawnFood({500.f, 500.f});
        const TickEvents ev = w.tick(dt);
        CHECK(ev.foodEaten.size() == 1 && ev.foodEaten[0] == foodId);
        CHECK(w.food().empty());
        CHECK(near(w.find(1)->mass, 10.f + w.config().foodMass));
    }

    // 7. Food is topped up toward the target, and reported as spawned.
    {
        GameConfig c = emptyArena();
        c.foodTarget = 5;
        World w(c, 1);
        CHECK(w.food().size() == 5);
        place(w, 1, w.food().front().pos, 10.f);     // sits on top of one food item
        const TickEvents ev = w.tick(dt);
        CHECK(ev.foodEaten.size() >= 1);
        CHECK(w.food().size() == 5);
        CHECK(ev.foodSpawned.size() == ev.foodEaten.size());
    }

    // 8. A much bigger, overlapping cell eats a smaller one.
    {
        World w(emptyArena(), 1);
        place(w, 1, {500.f, 500.f}, 100.f);          // radius 40
        place(w, 2, {505.f, 500.f}, 50.f);
        const TickEvents ev = w.tick(dt);
        CHECK(ev.deaths.size() == 1);
        CHECK(ev.deaths[0].victimId == 2 && ev.deaths[0].killerId == 1);
        CHECK(near(ev.deaths[0].finalMass, 50.f));
        CHECK(!w.find(2)->alive);
        CHECK(near(w.find(1)->mass, 150.f) && w.find(1)->kills == 1);
        CHECK(near(w.find(1)->peakMass, 150.f));
    }

    // 9. Eat ratio: 100 vs 90 is below 1.25x, so nobody dies (either direction).
    {
        World w(emptyArena(), 1);
        place(w, 1, {500.f, 500.f}, 100.f);
        place(w, 2, {505.f, 500.f}, 90.f);
        CHECK(w.tick(dt).deaths.empty());
        CHECK(w.find(1)->alive && w.find(2)->alive);
    }

    // 10. Too far apart: the centre must be within the bigger cell's radius.
    {
        World w(emptyArena(), 1);
        place(w, 1, {500.f, 500.f}, 100.f);          // radius 40
        place(w, 2, {600.f, 500.f}, 50.f);           // 100 units away
        CHECK(w.tick(dt).deaths.empty());
    }

    // 11. Dead cells don't move; respawn works exactly once.
    {
        World w(emptyArena(), 1);
        place(w, 1, {500.f, 500.f}, 100.f);
        place(w, 2, {505.f, 500.f}, 50.f);
        w.tick(dt);                                   // player 2 dies
        const Vec2 deadPos = w.find(2)->pos;
        w.setInput(2, 1, 1.f, 0.f);
        w.tick(dt);
        CHECK(w.find(2)->pos.x == deadPos.x && w.find(2)->pos.y == deadPos.y);

        CHECK(w.respawn(2));
        CHECK(w.find(2)->alive && w.find(2)->mass == 10.f && w.find(2)->kills == 0);
        CHECK(!w.respawn(2));                         // already alive
        CHECK(!w.respawn(99));                        // unknown id
    }

    // 12. Walls: the whole cell stays inside the arena.
    {
        World w(emptyArena(), 1);
        place(w, 1, {0.f, 0.f}, 10.f);
        w.setInput(1, 1, -1.f, -1.f);
        w.tick(dt);
        const float r = radiusForMass(10.f, w.config());
        CHECK(near(w.find(1)->pos.x, r) && near(w.find(1)->pos.y, r));
    }

    // 13. Spawn: the new cell appears inside the arena, away from the walls.
    {
        World w(emptyArena(), 7);
        for (std::uint32_t id = 1; id <= 20; ++id) {
            w.addPlayer(id, "x");
            const Vec2 p = w.find(id)->pos;
            CHECK(p.x >= 20.f && p.x <= 980.f && p.y >= 20.f && p.y <= 980.f);
        }
    }

    std::printf(failures == 0 ? "all game tests passed\n"
                              : "%d game test(s) FAILED\n", failures);
    return failures == 0 ? 0 : 1;
}