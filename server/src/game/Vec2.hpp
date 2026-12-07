#ifndef AGARIO_VEC2_HPP
#define AGARIO_VEC2_HPP

#include <cmath>

namespace agario::server {

    struct Vec2 {
        float x = 0.f;
        float y = 0.f;

        Vec2 operator+(Vec2 o) const { return {x + o.x, y + o.y}; }
        Vec2 operator-(Vec2 o) const { return {x - o.x, y - o.y}; }
        Vec2 operator*(float s) const { return {x * s, y * s}; }
        Vec2& operator+=(Vec2 o) { x += o.x; y += o.y; return *this; }

        float lengthSquared() const { return x * x + y * y; }
        float length() const { return std::sqrt(lengthSquared()); }
    };

}

#endif //AGARIO_VEC2_HPP
