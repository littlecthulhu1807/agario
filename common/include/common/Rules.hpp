#ifndef AGARIO_RULES_HPP
#define AGARIO_RULES_HPP

#include <cmath>

namespace agario {

    // Rules that client and server must agree on.
    constexpr float kRadiusFactor = 4.f;

    inline float radiusForMass(float mass) { return kRadiusFactor * std::sqrt(mass); }

}

#endif //AGARIO_RULES_HPP
