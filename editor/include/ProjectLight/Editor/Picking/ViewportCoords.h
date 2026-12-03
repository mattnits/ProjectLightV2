#pragma once

#include <glm/vec2.hpp>
#include <optional>

namespace ProjectLight
{
    [[nodiscard]] std::optional<glm::ivec2>
    ViewportToFramebufferPixel(const glm::vec2& normalizedPosition,
                               const glm::ivec2& framebufferSize);
}
