#ifndef AGARIO_GAMECONFIG_H
#define AGARIO_GAMECONFIG_H


#include <cstddef>
#include "common/Rules.hpp"

namespace agario::server {

    // All tunable game rules in one place.
    struct GameConfig {
        float worldWidth  = 4000.f;
        float worldHeight = 4000.f;

        std::size_t foodTarget = 800;
        std::size_t maxFoodSpawnPerTick = 20;
        float foodMass = 1.f;

        float startMass = 10.f;
        float radiusFactor = agario::kRadiusFactor;     // radius = radiusFactor * sqrt(mass)
        float eatRatio = 1.25f;         // must be this much heavier to eat a cell

        // speed = max(speedMin, speedBase / mass^speedExponent)   (units per second)
        float speedBase = 400.f;
        float speedExponent = 0.25f;
        float speedMin = 40.f;


        int spawnCandidates = 5;        // spawn point = best of N random points
    };

    float radiusForMass(float mass, const GameConfig& cfg);
    float speedForMass(float mass, const GameConfig& cfg);

}


#endif //AGARIO_GAMECONFIG_H
