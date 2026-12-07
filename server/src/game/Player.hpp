#ifndef AGARIO_PLAYER_HPP
#define AGARIO_PLAYER_HPP

#include <cstdint>
#include <string>

#include "Vec2.hpp"

namespace agario::server {

    struct Player {
        std::uint32_t id = 0;
        std::string nickname;

        Vec2 pos;
        float mass = 0.f;
        bool alive = false;

        Vec2 inputDir;                       // always normalized, or (0,0) = stand still
        std::uint32_t lastInputSeq = 0;      // client sequence numbers start at 1

        // Per-life stats, reset on respawn.
        float peakMass = 0.f;
        std::uint32_t kills = 0;
    };

}

#endif //AGARIO_PLAYER_HPP
