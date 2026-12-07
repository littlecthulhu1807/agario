#include "Camera.h"

#include <algorithm>
#include <cmath>

namespace agario::client {

    namespace {
        constexpr float kBaseHeight = 600.f;     // visible world units tall for a tiny cell
        constexpr float kZoomPerRadius = 6.f;    // extra visible height per unit of radius
        constexpr float kZoomSpeed = 3.f;        // higher = snappier zoom
    }

    void Camera::update(float dt, std::optional<sf::Vector2f> target, float targetRadius) {
        if (target) {                        // no target (dead): stay where we were
            center_ = *target;
            targetHeight_ = kBaseHeight + targetRadius * kZoomPerRadius;
        }
        // Frame-rate independent exponential smoothing.
        height_ += (targetHeight_ - height_) * (1.f - std::exp(-kZoomSpeed * dt));
    }

    sf::View Camera::view(sf::Vector2u windowSize) const {
        const float aspect = static_cast<float>(windowSize.x) /
                             static_cast<float>(std::max(1u, windowSize.y));
        return sf::View(center_, {height_ * aspect, height_});
    }

}
