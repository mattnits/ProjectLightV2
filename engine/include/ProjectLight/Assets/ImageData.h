#pragma once

#include <cstdint>
#include <vector>

namespace ProjectLight
{
    struct ImageData
    {
        std::uint32_t Width{};
        std::uint32_t Height{};
        std::vector<std::uint8_t> Pixels; // RGBA8; first row is the top of the image
    };
}
