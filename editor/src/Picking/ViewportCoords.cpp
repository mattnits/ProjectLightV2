#include "ProjectLight/Editor/Picking/ViewportCoords.h"

#include <cmath>

namespace ProjectLight
{
    std::optional<glm::ivec2> ViewportToFramebufferPixel(const glm::vec2& normalizedPosition,
                                                         const glm::ivec2& framebufferSize) {
        if (framebufferSize.x <= 0 || framebufferSize.y <= 0 ||
            !std::isfinite(normalizedPosition.x) || !std::isfinite(normalizedPosition.y)) {
            return std::nullopt;
        }
        if (normalizedPosition.x < 0.0F || normalizedPosition.x >= 1.0F ||
            normalizedPosition.y < 0.0F || normalizedPosition.y >= 1.0F) {
            return std::nullopt;
        }

        const int x =
            static_cast<int>(static_cast<double>(normalizedPosition.x) * framebufferSize.x);
        const int rowFromTop =
            static_cast<int>(static_cast<double>(normalizedPosition.y) * framebufferSize.y);

        return glm::ivec2{
            x,
            framebufferSize.y - 1 - rowFromTop,
        };
    }
}
