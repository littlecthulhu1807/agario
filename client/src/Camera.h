#ifndef AGARIO_CAMERA_H
#define AGARIO_CAMERA_H


#include <optional>

#include <SFML/Graphics.hpp>

namespace agario::client {

    // Follows the player and zooms out smoothly as the cell grows.
    class Camera {
    public:
        void update(float dt, std::optional<sf::Vector2f> target, float targetRadius);
        sf::View view(sf::Vector2u windowSize) const;

    private:
        sf::Vector2f center_{0.f, 0.f};
        float height_ = 700.f;          // visible world height, smoothed
        float targetHeight_ = 700.f;
    };

}


#endif //AGARIO_CAMERA_H
