#include <GLFW/glfw3.h>
#include <array>
#include <cstdint>
#include <glad/glad.h>
#include <gtest/gtest.h>
#include <stdexcept>
#include <vector>

#include "ProjectLight/Assets/ImageData.h"
#include "ProjectLight/Core/Log.h"
#include "ProjectLight/Renderer/Renderer.h"
#include "ProjectLight/Renderer/Texture2D.h"

namespace ProjectLight
{
    namespace
    {
        class Texture2DTests : public testing::Test
        {
        protected:
            void SetUp() override {
                ASSERT_EQ(glfwInit(), GLFW_TRUE);
                glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
                glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
                glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
                glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
                m_Window = glfwCreateWindow(32, 32, "Texture integration tests", nullptr, nullptr);
                ASSERT_NE(m_Window, nullptr) << "These optional tests require OpenGL 4.6";
                glfwMakeContextCurrent(m_Window);
                ASSERT_NE(gladLoadGLLoader(reinterpret_cast<GLADloadproc>(glfwGetProcAddress)), 0);
                m_GLLoaded = true;
            }

            void TearDown() override {
                if (m_GLLoaded) {
                    EXPECT_EQ(glGetError(), GL_NO_ERROR);
                }
                if (m_Window != nullptr) {
                    glfwDestroyWindow(m_Window);
                }
                glfwTerminate();
            }

        private:
            GLFWwindow* m_Window{};
            bool m_GLLoaded{};
        };
    }

    TEST_F(Texture2DTests, UploadsRgba8WithBottomFirstGpuRowsAndPreservesSource) {
        const ImageData image{
            .Width = 2,
            .Height = 2,
            .Pixels =
                {
                    255, 0, 0, 255, 0, 255, 0, 128,   // top row: red, green
                    0, 0, 255, 255, 255, 255, 255, 64 // bottom row: blue, white
                },
        };
        const std::vector<std::uint8_t> originalPixels = image.Pixels;
        const Texture2D texture{image};

        EXPECT_EQ(texture.GetWidth(), 2U);
        EXPECT_EQ(texture.GetHeight(), 2U);
        EXPECT_EQ(texture.GetFormat(), TextureFormat::RGBA8);
        EXPECT_EQ(image.Pixels, originalPixels);

        texture.Bind(1);
        GLint previousActiveTexture{};
        glGetIntegerv(GL_ACTIVE_TEXTURE, &previousActiveTexture);
        glActiveTexture(GL_TEXTURE1);
        GLint textureID{};
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &textureID);
        glActiveTexture(static_cast<GLenum>(previousActiveTexture));
        ASSERT_GT(textureID, 0);

        GLint internalFormat{};
        glGetTextureLevelParameteriv(static_cast<GLuint>(textureID), 0, GL_TEXTURE_INTERNAL_FORMAT,
                                     &internalFormat);
        EXPECT_EQ(internalFormat, GL_RGBA8);

        std::array<GLubyte, 16> gpuPixels{};
        glGetTextureImage(static_cast<GLuint>(textureID), 0, GL_RGBA, GL_UNSIGNED_BYTE,
                          static_cast<GLsizei>(gpuPixels.size()), gpuPixels.data());
        constexpr std::array<GLubyte, 16> expected{
            0,   0, 255, 255, 255, 255, 255, 64, // bottom row
            255, 0, 0,   255, 0,   255, 0,   128 // top row
        };
        EXPECT_EQ(gpuPixels, expected);
        glBindTextureUnit(1, 0);
    }

    TEST_F(Texture2DTests, RejectsInvalidDimensionsAndPixelCounts) {
        const ImageData zeroWidth{.Width = 0, .Height = 1};
        EXPECT_THROW(Texture2D texture{zeroWidth}, std::invalid_argument);

        const ImageData tooFewPixels{.Width = 2, .Height = 1, .Pixels = {1, 2, 3, 4}};
        EXPECT_THROW(Texture2D texture{tooFewPixels}, std::invalid_argument);

        const ImageData tooManyPixels{.Width = 1, .Height = 1, .Pixels = {1, 2, 3, 4, 5}};
        EXPECT_THROW(Texture2D texture{tooManyPixels}, std::invalid_argument);

        GLint maxTextureSize{};
        glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxTextureSize);
        ASSERT_GT(maxTextureSize, 0);
        const ImageData oversized{
            .Width = static_cast<std::uint32_t>(maxTextureSize) + 1U,
            .Height = 1,
        };
        EXPECT_THROW(Texture2D texture{oversized}, std::length_error);
    }

    TEST_F(Texture2DTests, DestructorReleasesGpuTexture) {
        GLuint textureID{};
        {
            const ImageData image{.Width = 1, .Height = 1, .Pixels = {10, 20, 30, 255}};
            const Texture2D texture{image};
            texture.Bind(0);
            GLint boundTexture{};
            glGetIntegerv(GL_TEXTURE_BINDING_2D, &boundTexture);
            ASSERT_GT(boundTexture, 0);
            textureID = static_cast<GLuint>(boundTexture);
            EXPECT_EQ(glIsTexture(textureID), GL_TRUE);
        }
        EXPECT_EQ(glIsTexture(textureID), GL_FALSE);
    }

    TEST_F(Texture2DTests, RendererOwnsTexturesUntilItsDestruction) {
        Log log;
        GLuint firstID{};
        GLuint secondID{};
        {
            Renderer renderer;
            const Texture2D* first{};
            {
                const ImageData image{.Width = 1, .Height = 1, .Pixels = {255, 0, 0, 255}};
                first = &renderer.CreateTexture(image);
            }

            const ImageData secondImage{.Width = 1, .Height = 1, .Pixels = {0, 0, 255, 255}};
            const Texture2D& second = renderer.CreateTexture(secondImage);

            glActiveTexture(GL_TEXTURE0);
            first->Bind(0);
            GLint boundTexture{};
            glGetIntegerv(GL_TEXTURE_BINDING_2D, &boundTexture);
            ASSERT_GT(boundTexture, 0);
            firstID = static_cast<GLuint>(boundTexture);

            second.Bind(0);
            glGetIntegerv(GL_TEXTURE_BINDING_2D, &boundTexture);
            ASSERT_GT(boundTexture, 0);
            secondID = static_cast<GLuint>(boundTexture);
            EXPECT_NE(firstID, secondID);

            first->Bind(0);
            glGetIntegerv(GL_TEXTURE_BINDING_2D, &boundTexture);
            EXPECT_EQ(static_cast<GLuint>(boundTexture), firstID);
            std::array<GLubyte, 4> firstPixel{};
            glGetTextureImage(firstID, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                              static_cast<GLsizei>(firstPixel.size()), firstPixel.data());
            EXPECT_EQ(firstPixel, (std::array<GLubyte, 4>{255, 0, 0, 255}));
        }

        EXPECT_EQ(glIsTexture(firstID), GL_FALSE);
        EXPECT_EQ(glIsTexture(secondID), GL_FALSE);
    }
}
