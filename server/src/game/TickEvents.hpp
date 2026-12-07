#ifndef AGARIO_TICKEVENTS_HPP
#define AGARIO_TICKEVENTS_HPP

#include <cstdint>
#include <vector>

#include "Food.hpp"

namespace agario::server {

    struct Death {
        std::uint32_t victimId = 0;
        std::uint32_t killerId = 0;
        float finalMass = 0.f;
    };

    // Everything the network layer needs to broadcast after one simulation tick.
    struct TickEvents {
        std::vector<std::uint32_t> foodEaten;
        std::vector<Food> foodSpawned;
        std::vector<Death> deaths;

        bool empty() const {
            return foodEaten.empty() && foodSpawned.empty() && deaths.empty();
        }
    };

}

#endif //AGARIO_TICKEVENTS_HPP
