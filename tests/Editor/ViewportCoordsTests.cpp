#include <array>
#include <cmath>
#include <glm/vec2.hpp>
#include <gtest/gtest.h>
#include <limits>

#include "ProjectLight/Editor/Picking/ViewportCoords.h"

namespace ProjectLight
{
    namespace
    {
        void ExpectPixel(const glm::vec2& position, const glm::ivec2& size,
                         const glm::ivec2& expected) {
            const auto pixel = ViewportToFramebufferPixel(position, size);
            ASSERT_TRUE(pixel.has_value());
            EXPECT_EQ(pixel->x, expected.x);
            EXPECT_EQ(pixel->y, expected.y);
        }
    }

    TEST(ViewportCoordsTests, TopLeftAndLastInteriorPixelUseBottomLeftOrigin) {
        const float lastInside = std::nextafter(1.0F, 0.0F);
        ExpectPixel({0.0F, 0.0F}, {100, 80}, {0, 79});
        ExpectPixel({lastInside, 0.0F}, {100, 80}, {99, 79});
        ExpectPixel({0.0F, lastInside}, {100, 80}, {0, 0});
        ExpectPixel({lastInside, lastInside}, {100, 80}, {99, 0});
    }

    TEST(ViewportCoordsTests, NormalizedPositionsScaleToPhysicalFramebufferPixels) {
        ExpectPixel({0.75F, 0.25F}, {960, 540}, {720, 404});
        ExpectPixel({0.75F, 0.25F}, {1920, 1080}, {1440, 809});
        ExpectPixel({0.25F, 0.75F}, {2560, 1440}, {640, 359});
    }

    TEST(ViewportCoordsTests, CenterWorksForEvenAndOddDimensions) {
        ExpectPixel({0.5F, 0.5F}, {100, 100}, {50, 49});
        ExpectPixel({0.5F, 0.5F}, {101, 81}, {50, 40});
    }

    TEST(ViewportCoordsTests, PixelBoundariesSelectContainingPixelWithoutRounding) {
        const float beforeBoundary = std::nextafter(0.25F, 0.0F);
        ExpectPixel({beforeBoundary, beforeBoundary}, {4, 4}, {0, 3});
        ExpectPixel({0.25F, 0.25F}, {4, 4}, {1, 2});
        ExpectPixel({0.5F, 0.5F}, {4, 4}, {2, 1});
    }

    TEST(ViewportCoordsTests, OnePixelFramebufferMapsEveryValidPositionToZero) {
        ExpectPixel({0.0F, 0.0F}, {1, 1}, {0, 0});
        ExpectPixel({0.5F, 0.5F}, {1, 1}, {0, 0});
        const float lastInside = std::nextafter(1.0F, 0.0F);
        ExpectPixel({lastInside, lastInside}, {1, 1}, {0, 0});
    }

    TEST(ViewportCoordsTests, PositionsOutsideHalfOpenImageBoundsAreRejected) {
        const std::array<glm::vec2, 6> invalidPositions{
            glm::vec2{-0.01F, 0.5F}, glm::vec2{0.5F, -0.01F}, glm::vec2{1.0F, 0.5F},
            glm::vec2{0.5F, 1.0F},   glm::vec2{1.01F, 0.5F},  glm::vec2{0.5F, 1.01F},
        };
        for (const glm::vec2& position : invalidPositions) {
            EXPECT_FALSE(ViewportToFramebufferPixel(position, {100, 100}).has_value());
        }
    }

    TEST(ViewportCoordsTests, NonpositiveFramebufferDimensionsAreRejected) {
        const std::array<glm::ivec2, 5> invalidSizes{
            glm::ivec2{0, 100},  glm::ivec2{100, 0},  glm::ivec2{0, 0},
            glm::ivec2{-1, 100}, glm::ivec2{100, -1},
        };
        for (const glm::ivec2& size : invalidSizes) {
            EXPECT_FALSE(ViewportToFramebufferPixel({0.5F, 0.5F}, size).has_value());
        }
    }

    TEST(ViewportCoordsTests, NonfiniteCoordinatesAreRejectedBeforeIntegerConversion) {
        const std::array<float, 3> invalidValues{
            std::numeric_limits<float>::quiet_NaN(),
            std::numeric_limits<float>::infinity(),
            -std::numeric_limits<float>::infinity(),
        };
        for (const float value : invalidValues) {
            EXPECT_FALSE(ViewportToFramebufferPixel({value, 0.5F}, {100, 100}).has_value());
            EXPECT_FALSE(ViewportToFramebufferPixel({0.5F, value}, {100, 100}).has_value());
        }
    }

    TEST(ViewportCoordsTests, LargestDimensionsAndNearEdgeCoordinatesRemainInBounds) {
        constexpr int dimension = std::numeric_limits<int>::max();
        const float lastInside = std::nextafter(1.0F, 0.0F);
        const auto pixel =
            ViewportToFramebufferPixel({lastInside, lastInside}, {dimension, dimension});

        ASSERT_TRUE(pixel.has_value());
        EXPECT_GE(pixel->x, 0);
        EXPECT_LT(pixel->x, dimension);
        EXPECT_GE(pixel->y, 0);
        EXPECT_LT(pixel->y, dimension);
    }
}
