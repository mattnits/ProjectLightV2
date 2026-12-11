#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <string>
#include <system_error>
#include <vector>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "ProjectLight/Assets/ImageLoader.h"
#include "stb_image_write.h"

namespace ProjectLight
{
    namespace
    {
        namespace fs = std::filesystem;

        class ImageLoaderTests : public testing::Test
        {
        protected:
            void SetUp() override {
                const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
                m_TempRoot = fs::path{testing::TempDir()} /
                             ("ProjectLight_ImageLoaderTests_" + std::to_string(stamp));
                ASSERT_TRUE(fs::create_directory(m_TempRoot));
            }

            void TearDown() override {
                std::error_code error;
                fs::remove_all(m_TempRoot, error);
                EXPECT_FALSE(error) << error.message();
            }

            fs::path m_TempRoot;
        };
    }

    TEST_F(ImageLoaderTests, LoadsPngAsOwnedTopFirstRgbaPixelsAndClearsPreviousError) {
        constexpr std::array<std::uint8_t, 16> pixels{
            255, 0, 0, 255, 0, 255, 0, 128, 0, 0, 255, 255, 255, 255, 0, 0,
        };
        const fs::path imageFile = m_TempRoot / "colors.PNG";
        ASSERT_EQ(stbi_write_png(imageFile.string().c_str(), 2, 2, 4, pixels.data(), 0), 1);

        std::string error = "old error";
        const auto image = LoadImageFile(imageFile, error);
        ASSERT_TRUE(image.has_value()) << error;
        EXPECT_TRUE(error.empty());
        EXPECT_EQ(image->Width, 2U);
        EXPECT_EQ(image->Height, 2U);
        const std::vector<std::uint8_t> expected(pixels.begin(), pixels.end());
        EXPECT_EQ(image->Pixels, expected);

        ASSERT_TRUE(fs::remove(imageFile));
        EXPECT_EQ(image->Pixels, expected);
    }

    TEST_F(ImageLoaderTests, LoadsJpegAsOpaqueRgbaPixels) {
        std::vector<std::uint8_t> rgb(8U * 8U * 3U);
        for (std::size_t pixel = 0; pixel < 64U; ++pixel) {
            rgb[pixel * 3U] = 20;
            rgb[pixel * 3U + 1U] = 100;
            rgb[pixel * 3U + 2U] = 200;
        }

        const fs::path imageFile = m_TempRoot / "solid.jpeg";
        ASSERT_EQ(stbi_write_jpg(imageFile.string().c_str(), 8, 8, 3, rgb.data(), 95), 1);

        std::string error;
        const auto image = LoadImageFile(imageFile, error);
        ASSERT_TRUE(image.has_value()) << error;
        EXPECT_TRUE(error.empty());
        EXPECT_EQ(image->Width, 8U);
        EXPECT_EQ(image->Height, 8U);
        ASSERT_EQ(image->Pixels.size(), 8U * 8U * 4U);
        for (std::size_t pixel = 0; pixel < 64U; ++pixel) {
            EXPECT_NEAR(image->Pixels[pixel * 4U], 20, 10);
            EXPECT_NEAR(image->Pixels[pixel * 4U + 1U], 100, 10);
            EXPECT_NEAR(image->Pixels[pixel * 4U + 2U], 200, 10);
            EXPECT_EQ(image->Pixels[pixel * 4U + 3U], 255);
        }
    }

    TEST_F(ImageLoaderTests, ReportsMissingEmptyUnsupportedAndCorruptFiles) {
        std::string error;
        EXPECT_FALSE(LoadImageFile(m_TempRoot / "missing.png", error).has_value());
        EXPECT_FALSE(error.empty());

        const fs::path emptyFile = m_TempRoot / "empty.png";
        std::ofstream{emptyFile}.close();
        EXPECT_FALSE(LoadImageFile(emptyFile, error).has_value());
        EXPECT_EQ(error, "Image file is empty");

        const fs::path unsupportedFile = m_TempRoot / "image.bmp";
        constexpr std::array<std::uint8_t, 4> pixel{1, 2, 3, 255};
        ASSERT_EQ(stbi_write_png(unsupportedFile.string().c_str(), 1, 1, 4, pixel.data(), 0), 1);
        EXPECT_FALSE(LoadImageFile(unsupportedFile, error).has_value());
        EXPECT_EQ(error, "Only PNG and JPEG images are supported");

        const fs::path corruptFile = m_TempRoot / "corrupt.png";
        std::ofstream{corruptFile, std::ios::binary} << "not an image";
        EXPECT_FALSE(LoadImageFile(corruptFile, error).has_value());
        EXPECT_FALSE(error.empty());
    }

    TEST_F(ImageLoaderTests, RejectsOversizedDimensionsBeforeDecodingPixels) {
        const fs::path imageFile = m_TempRoot / "too-wide.png";
        const std::vector<std::uint8_t> pixels(16'385U * 4U, 255);
        ASSERT_EQ(stbi_write_png(imageFile.string().c_str(), 16'385, 1, 4, pixels.data(), 0), 1);

        std::string error;
        EXPECT_FALSE(LoadImageFile(imageFile, error).has_value());
        EXPECT_EQ(error, "Image dimensions exceed supported limits");
    }
}
