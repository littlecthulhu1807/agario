#include "GameConfig.h"

#include <algorithm>
#include <cmath>

namespace agario::server {

    float radiusForMass(float mass, const GameConfig& cfg) {
        return cfg.radiusFactor * std::sqrt(mass);
    }

    float speedForMass(float mass, const GameConfig& cfg) {
        return std::max(cfg.speedMin, cfg.speedBase / std::pow(mass, cfg.speedExponent));
    }

}