#pragma once

#include <glm/vec3.hpp>

namespace ProjectLight
{
    struct BoundingBox
    {
        glm::vec3 Minimum{0.0F};
        glm::vec3 Maximum{0.0F};
    };
}
