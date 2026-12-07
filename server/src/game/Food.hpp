#ifndef AGARIO_FOOD_HPP
#define AGARIO_FOOD_HPP

#pragma once

#include <cstdint>

#include "Vec2.hpp"

namespace agario::server {

    struct Food {
        std::uint32_t id = 0;
        Vec2 pos;
    };

}

#endif //AGARIO_FOOD_HPP
