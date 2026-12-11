#include <GLFW/glfw3.h>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>
#include <gtest/gtest.h>
#include <memory>
#include <stdexcept>

#include "ProjectLight/Assets/AssetHandle.h"
#include "ProjectLight/Assets/DefaultMeshAssets.h"
#include "ProjectLight/Core/Log.h"
#include "ProjectLight/Editor/Picking/EntityPickMap.h"
#include "ProjectLight/Math/BoundingBox.h"
#include "ProjectLight/Renderer/Framebuffer.h"
#include "ProjectLight/Renderer/LineRenderer.h"
#include "ProjectLight/Renderer/Mesh.h"
#include "ProjectLight/Renderer/MeshData.h"
#include "ProjectLight/Renderer/Renderer.h"
#include "ProjectLight/Renderer/Shader.h"
#include "ProjectLight/Scene/Components/MeshRendererComponent.h"
#include "ProjectLight/Scene/Scene.h"

namespace ProjectLight
{
    namespace
    {
        class FramebufferTests : public testing::Test
        {
        protected:
            void SetUp() override {
                m_Log = std::make_unique<Log>();
                ASSERT_EQ(glfwInit(), GLFW_TRUE);
                glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
                glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
                glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
                glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
                m_Window =
                    glfwCreateWindow(32, 32, "Framebuffer integration tests", nullptr, nullptr);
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
                m_Log.reset();
            }

            static GLuint Attachment(const Framebuffer& framebuffer, GLenum attachment) {
                GLint object = 0;
                glGetNamedFramebufferAttachmentParameteriv(framebuffer.GetRendererID(), attachment,
                                                           GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME,
                                                           &object);
                return static_cast<GLuint>(object);
            }

            static GLenum DrawBuffer(const Framebuffer& framebuffer, GLenum buffer) {
                framebuffer.Bind();
                GLint attachment = 0;
                glGetIntegerv(buffer, &attachment);
                Framebuffer::Unbind();
                return static_cast<GLenum>(attachment);
            }

            static MeshData CreateTriangleData() {
                return MeshData{
                    .Vertices =
                        {
                            MeshVertex{.Position = {-0.8F, -0.8F, 0.0F}},
                            MeshVertex{.Position = {0.8F, -0.8F, 0.0F}},
                            MeshVertex{.Position = {0.0F, 0.8F, 0.0F}},
                        },
                    .Indices = {0, 1, 2},
                };
            }

            static Shader CreateMeshShader() {
                const std::filesystem::path directory{PROJECTLIGHT_TEST_MESH_SHADER_DIR};
                return Shader::FromFiles(directory / "Mesh.vert", directory / "Mesh.frag");
            }

        private:
            std::unique_ptr<Log> m_Log;
            GLFWwindow* m_Window{};
            bool m_GLLoaded{};
        };
    }

    TEST_F(FramebufferTests, BuiltInMeshHandlesShareCachedResourcesAndRejectUnknownHandles) {
        const Renderer renderer;
        constexpr std::array<AssetHandle, 4> handles{
            DefaultMeshAssets::Cube,
            DefaultMeshAssets::Plane,
            DefaultMeshAssets::Cone,
            DefaultMeshAssets::Sphere,
        };
        std::array<const Mesh*, handles.size()> meshes{};

        for (std::size_t index = 0; index < handles.size(); ++index) {
            meshes[index] = renderer.ResolveMesh(handles[index]);
            ASSERT_NE(meshes[index], nullptr);
            EXPECT_EQ(renderer.ResolveMesh(handles[index]), meshes[index]);
            EXPECT_GT(meshes[index]->GetVertexArray().GetIndexCount(), 0U);

            for (std::size_t previous = 0; previous < index; ++previous) {
                EXPECT_NE(meshes[index], meshes[previous]);
            }
        }

        EXPECT_FLOAT_EQ(meshes[0]->GetBounds().Maximum.y, 0.5F);
        EXPECT_FLOAT_EQ(meshes[1]->GetBounds().Minimum.y, 0.0F);
        EXPECT_FLOAT_EQ(meshes[1]->GetBounds().Maximum.y, 0.0F);
        EXPECT_EQ(renderer.ResolveMesh(AssetHandle{}), nullptr);
        EXPECT_EQ(renderer.ResolveMesh(AssetHandle{0xFFFF'FFFF'FFFF'0005ULL}), nullptr);
    }

    TEST_F(FramebufferTests, PickingDisabledRejectsEnableAndRead) {
        const Framebuffer framebuffer{{4, 3, false}};

        EXPECT_EQ(glCheckNamedFramebufferStatus(framebuffer.GetRendererID(), GL_FRAMEBUFFER),
                  GL_FRAMEBUFFER_COMPLETE);
        EXPECT_THROW(framebuffer.SetPickingOutputEnabled(true), std::logic_error);
        EXPECT_THROW(static_cast<void>(framebuffer.ReadPickingID(0, 0)), std::logic_error);
        framebuffer.SetPickingOutputEnabled(false);
        framebuffer.Clear(glm::vec4{0.0F});
        EXPECT_EQ(DrawBuffer(framebuffer, GL_DRAW_BUFFER0), GL_COLOR_ATTACHMENT0);
        EXPECT_EQ(DrawBuffer(framebuffer, GL_DRAW_BUFFER1), GL_NONE);
    }

    TEST_F(FramebufferTests, IntegerAttachmentReadsExactPixelsAndRejectsInvalidCoordinates) {
        const Framebuffer framebuffer{{4, 3, true}};
        const GLuint pickingTexture = Attachment(framebuffer, GL_COLOR_ATTACHMENT1);
        GLint internalFormat = 0;
        glGetTextureLevelParameteriv(pickingTexture, 0, GL_TEXTURE_INTERNAL_FORMAT,
                                     &internalFormat);
        EXPECT_EQ(internalFormat, GL_R32UI);
        constexpr std::array<std::uint32_t, 12> pixels{
            0, 1, 42, 0xFFFFFFFFU, 100, 101, 102, 103, 200, 201, 202, 203,
        };
        glTextureSubImage2D(pickingTexture, 0, 0, 0, 4, 3, GL_RED_INTEGER, GL_UNSIGNED_INT,
                            pixels.data());

        EXPECT_EQ(framebuffer.ReadPickingID(0, 0), 0);
        EXPECT_EQ(framebuffer.ReadPickingID(2, 0), 42);
        EXPECT_EQ(framebuffer.ReadPickingID(3, 0), 0xFFFFFFFFU);
        EXPECT_EQ(framebuffer.ReadPickingID(1, 1), 101);
        EXPECT_EQ(framebuffer.ReadPickingID(3, 2), 203);
        EXPECT_THROW(static_cast<void>(framebuffer.ReadPickingID(-1, 0)), std::out_of_range);
        EXPECT_THROW(static_cast<void>(framebuffer.ReadPickingID(0, -1)), std::out_of_range);
        EXPECT_THROW(static_cast<void>(framebuffer.ReadPickingID(4, 0)), std::out_of_range);
        EXPECT_THROW(static_cast<void>(framebuffer.ReadPickingID(0, 3)), std::out_of_range);
    }

    TEST_F(FramebufferTests, ClearResetsPickingEvenWhenPickingOutputIsDisabled) {
        const Framebuffer framebuffer{{4, 3, true}};
        framebuffer.SetPickingOutputEnabled(true);
        constexpr std::array<GLuint, 4> previousID{123, 0, 0, 0};
        glClearNamedFramebufferuiv(framebuffer.GetRendererID(), GL_COLOR, 1, previousID.data());
        ASSERT_EQ(framebuffer.ReadPickingID(2, 1), 123);
        framebuffer.SetPickingOutputEnabled(false);

        framebuffer.Clear(glm::vec4{1.0F, 0.0F, 1.0F, 1.0F});

        for (int y = 0; y < 3; ++y) {
            for (int x = 0; x < 4; ++x) {
                EXPECT_EQ(framebuffer.ReadPickingID(x, y), 0);
            }
        }
        std::array<GLubyte, 4> color{};
        glGetTextureSubImage(framebuffer.GetColorAttachmentRendererID(), 0, 0, 0, 0, 1, 1, 1,
                             GL_RGBA, GL_UNSIGNED_BYTE, static_cast<GLsizei>(color.size()),
                             color.data());
        EXPECT_EQ(color, (std::array<GLubyte, 4>{255, 0, 255, 255}));
    }

    TEST_F(FramebufferTests, OutputRoutingEnablesAndDisablesSecondAttachment) {
        const Framebuffer framebuffer{{4, 3, true}};
        EXPECT_EQ(DrawBuffer(framebuffer, GL_DRAW_BUFFER0), GL_COLOR_ATTACHMENT0);
        EXPECT_EQ(DrawBuffer(framebuffer, GL_DRAW_BUFFER1), GL_NONE);

        framebuffer.SetPickingOutputEnabled(true);
        EXPECT_EQ(DrawBuffer(framebuffer, GL_DRAW_BUFFER0), GL_COLOR_ATTACHMENT0);
        EXPECT_EQ(DrawBuffer(framebuffer, GL_DRAW_BUFFER1), GL_COLOR_ATTACHMENT1);

        framebuffer.SetPickingOutputEnabled(false);
        EXPECT_EQ(DrawBuffer(framebuffer, GL_DRAW_BUFFER0), GL_COLOR_ATTACHMENT0);
        EXPECT_EQ(DrawBuffer(framebuffer, GL_DRAW_BUFFER1), GL_NONE);
    }

    TEST_F(FramebufferTests, ResizeRecreatesPickingStorageAndPreservesSpecification) {
        Framebuffer framebuffer{{4, 3, true}};
        framebuffer.SetPickingOutputEnabled(true);
        framebuffer.Resize(7, 5);

        EXPECT_EQ(framebuffer.GetSpecification().Width, 7);
        EXPECT_EQ(framebuffer.GetSpecification().Height, 5);
        EXPECT_TRUE(framebuffer.GetSpecification().EnablePicking);
        EXPECT_EQ(glCheckNamedFramebufferStatus(framebuffer.GetRendererID(), GL_FRAMEBUFFER),
                  GL_FRAMEBUFFER_COMPLETE);
        const GLuint pickingTexture = Attachment(framebuffer, GL_COLOR_ATTACHMENT1);
        GLint width = 0;
        GLint height = 0;
        glGetTextureLevelParameteriv(pickingTexture, 0, GL_TEXTURE_WIDTH, &width);
        glGetTextureLevelParameteriv(pickingTexture, 0, GL_TEXTURE_HEIGHT, &height);
        EXPECT_EQ(width, 7);
        EXPECT_EQ(height, 5);
        EXPECT_EQ(DrawBuffer(framebuffer, GL_DRAW_BUFFER1), GL_NONE);
        framebuffer.Clear(glm::vec4{0.0F});
        EXPECT_EQ(framebuffer.ReadPickingID(6, 4), 0);
        EXPECT_THROW(static_cast<void>(framebuffer.ReadPickingID(7, 4)), std::out_of_range);
        EXPECT_THROW(static_cast<void>(framebuffer.ReadPickingID(6, 5)), std::out_of_range);
        framebuffer.Resize(0, 0);
        EXPECT_EQ(framebuffer.GetSpecification().Width, 7);
        EXPECT_EQ(framebuffer.GetSpecification().Height, 5);
    }

    TEST_F(FramebufferTests, MeshShaderWritesUnsignedIDsAndColorOnlyDrawPreservesThem) {
        const Renderer renderer;
        const Framebuffer framebuffer{{32, 32, true}};
        const Mesh mesh{CreateTriangleData()};
        const Shader shader = CreateMeshShader();
        framebuffer.Bind();
        framebuffer.Clear(glm::vec4{0.0F});
        framebuffer.SetPickingOutputEnabled(true);
        shader.SetMatrix4("u_ViewProjection", glm::mat4{1.0F});
        shader.SetMatrix4("u_Model", glm::mat4{1.0F});
        constexpr std::uint32_t expectedID = 0xFEDCBA98U;
        shader.SetUInt("u_PickingID", expectedID);

        renderer.DrawIndexed(shader, mesh.GetVertexArray(), PrimitiveTopology::Triangles);

        EXPECT_EQ(framebuffer.ReadPickingID(16, 16), expectedID);
        EXPECT_EQ(framebuffer.ReadPickingID(0, 0), 0);

        framebuffer.SetPickingOutputEnabled(false);
        shader.SetUInt("u_PickingID", 42);
        shader.SetMatrix4("u_Model",
                          glm::translate(glm::mat4{1.0F}, glm::vec3{0.0F, 0.0F, -0.25F}));
        renderer.DrawIndexed(shader, mesh.GetVertexArray(), PrimitiveTopology::Triangles);

        EXPECT_EQ(framebuffer.ReadPickingID(16, 16), expectedID);
        Framebuffer::Unbind();
    }

    TEST_F(FramebufferTests, SceneRenderIDsResolveNearestVisibleEntityAndResetEachFrame) {
        const Renderer renderer;
        const Framebuffer framebuffer{{32, 32, true}};
        const Mesh mesh{CreateTriangleData()};
        const Shader shader = CreateMeshShader();
        Scene scene;
        EntityPickMap picking;
        const Entity nearEntity = scene.CreateEntity("Near");
        const Entity farEntity = scene.CreateEntity("Far");
        const Entity unassigned = scene.CreateEntity("Unassigned");
        scene.AddComponent<MeshRendererComponent>(nearEntity).MeshAsset = DefaultMeshAssets::Cube;
        scene.AddComponent<MeshRendererComponent>(farEntity).MeshAsset = DefaultMeshAssets::Cube;
        static_cast<void>(scene.AddComponent<MeshRendererComponent>(unassigned));
        scene.GetEntityTransform(nearEntity).Translation.z = -0.25F;
        scene.GetEntityTransform(farEntity).Translation.z = 0.25F;

        const auto renderScene = [&]() {
            picking.Clear();
            framebuffer.Bind();
            framebuffer.SetPickingOutputEnabled(false);
            framebuffer.Clear(glm::vec4{0.0F});
            framebuffer.SetPickingOutputEnabled(true);
            shader.SetMatrix4("u_ViewProjection", glm::mat4{1.0F});
            int submissions = 0;
            scene.ForEachRenderable([&](Entity entity, AssetHandle meshAsset,
                                        const glm::mat4& worldMatrix) {
                EXPECT_TRUE(scene.IsValid(entity));
                EXPECT_EQ(meshAsset, DefaultMeshAssets::Cube);
                const std::uint32_t pickingID = picking.Register(entity);
                shader.SetUInt("u_PickingID", pickingID);
                shader.SetMatrix4("u_Model", worldMatrix);
                renderer.DrawIndexed(shader, mesh.GetVertexArray(), PrimitiveTopology::Triangles);
                ++submissions;
            });
            framebuffer.SetPickingOutputEnabled(false);
            Framebuffer::Unbind();
            return submissions;
        };

        EXPECT_EQ(renderScene(), 2);
        EXPECT_EQ(picking.Resolve(scene, framebuffer.ReadPickingID(16, 16)), nearEntity);
        EXPECT_EQ(framebuffer.ReadPickingID(0, 0), EntityPickMap::NoEntityID);
        EXPECT_FALSE(picking.Resolve(scene, framebuffer.ReadPickingID(0, 0)).IsValid());

        scene.GetComponent<MeshRendererComponent>(nearEntity).IsVisible = false;
        EXPECT_EQ(renderScene(), 1);
        EXPECT_EQ(picking.Resolve(scene, framebuffer.ReadPickingID(16, 16)), farEntity);

        scene.GetComponent<MeshRendererComponent>(farEntity).IsVisible = false;
        EXPECT_EQ(renderScene(), 0);
        EXPECT_EQ(framebuffer.ReadPickingID(16, 16), EntityPickMap::NoEntityID);
        EXPECT_FALSE(picking.Resolve(scene, 1).IsValid());
    }

    TEST_F(FramebufferTests, MeshBoundsOutsideOriginContainEveryCoordinateExtreme) {
        const MeshData data{
            .Vertices =
                {
                    MeshVertex{.Position = {2.0F, 4.0F, 8.0F}},
                    MeshVertex{.Position = {6.0F, 3.0F, 9.0F}},
                    MeshVertex{.Position = {4.0F, 5.0F, 7.0F}},
                },
            .Indices = {0, 1, 2},
        };
        const Mesh mesh{data};

        EXPECT_EQ(mesh.GetBounds().Minimum, (glm::vec3{2.0F, 3.0F, 7.0F}));
        EXPECT_EQ(mesh.GetBounds().Maximum, (glm::vec3{6.0F, 5.0F, 9.0F}));
    }

    TEST_F(FramebufferTests, MeshBoundsEntirelyNegativeDoNotIncludeOrigin) {
        const MeshData data{
            .Vertices =
                {
                    MeshVertex{.Position = {-2.0F, -4.0F, -8.0F}},
                    MeshVertex{.Position = {-6.0F, -3.0F, -9.0F}},
                    MeshVertex{.Position = {-4.0F, -5.0F, -7.0F}},
                },
            .Indices = {0, 1, 2},
        };
        const Mesh mesh{data};

        EXPECT_EQ(mesh.GetBounds().Minimum, (glm::vec3{-6.0F, -5.0F, -9.0F}));
        EXPECT_EQ(mesh.GetBounds().Maximum, (glm::vec3{-2.0F, -3.0F, -7.0F}));
    }

    TEST_F(FramebufferTests, PlanarMeshBoundsKeepZeroThicknessAndOwnTheirValues) {
        MeshData data = CreateTriangleData();
        const Mesh mesh{data};
        data.Vertices.clear();

        EXPECT_EQ(mesh.GetBounds().Minimum, (glm::vec3{-0.8F, -0.8F, 0.0F}));
        EXPECT_EQ(mesh.GetBounds().Maximum, (glm::vec3{0.8F, 0.8F, 0.0F}));
    }

    TEST_F(FramebufferTests, SelectionBoxAppliesWorldTransformAndFlushDoesNotRepeatLines) {
        Renderer renderer;
        LineRenderer lines;
        const Framebuffer framebuffer{{32, 32, false}};
        const BoundingBox bounds{
            .Minimum = {-0.5F, -0.5F, -0.1F},
            .Maximum = {0.5F, 0.5F, 0.1F},
        };
        glm::mat4 world = glm::translate(glm::mat4{1.0F}, glm::vec3{0.125F, 0.0625F, 0.0F});
        world = glm::rotate(world, glm::radians(90.0F), glm::vec3{0.0F, 0.0F, 1.0F});
        world = glm::scale(world, glm::vec3{0.75F, 0.5F, 1.0F});
        framebuffer.Bind();
        framebuffer.Clear(glm::vec4{0.0F});

        lines.AddBoundingBox(bounds, world, glm::vec3{1.0F, 0.5F, 0.0F});
        lines.Flush(renderer, glm::mat4{1.0F});

        EXPECT_EQ(renderer.GetStatistics().DrawCalls, 1);
        EXPECT_EQ(renderer.GetStatistics().VerticesSubmitted, 24);
        EXPECT_EQ(bounds.Minimum, (glm::vec3{-0.5F, -0.5F, -0.1F}));
        EXPECT_EQ(bounds.Maximum, (glm::vec3{0.5F, 0.5F, 0.1F}));

        std::array<GLubyte, 32 * 32 * 4> pixels{};
        glGetTextureImage(framebuffer.GetColorAttachmentRendererID(), 0, GL_RGBA, GL_UNSIGNED_BYTE,
                          static_cast<GLsizei>(sizeof(pixels)), pixels.data());
        int coloredPixels = 0;
        std::array<int, 4> edgePixels{};
        for (int y = 0; y < 32; ++y) {
            for (int x = 0; x < 32; ++x) {
                const auto offset = static_cast<std::size_t>((y * 32 + x) * 4);
                if (pixels[offset] == 0) {
                    continue;
                }
                ++coloredPixels;
                EXPECT_EQ(pixels[offset], 255);
                EXPECT_NEAR(pixels[offset + 1], 128, 1);
                EXPECT_EQ(pixels[offset + 2], 0);
                const float pixelX = static_cast<float>(x) + 0.5F;
                const float pixelY = static_cast<float>(y) + 0.5F;
                const bool left = std::abs(pixelX - 14.0F) <= 1.0F;
                const bool right = std::abs(pixelX - 22.0F) <= 1.0F;
                const bool bottom = std::abs(pixelY - 11.0F) <= 1.0F;
                const bool top = std::abs(pixelY - 23.0F) <= 1.0F;
                EXPECT_TRUE(left || right || bottom || top);
                EXPECT_GE(pixelX, 13.0F);
                EXPECT_LE(pixelX, 23.0F);
                EXPECT_GE(pixelY, 10.0F);
                EXPECT_LE(pixelY, 24.0F);
                edgePixels[0] += left ? 1 : 0;
                edgePixels[1] += right ? 1 : 0;
                edgePixels[2] += bottom ? 1 : 0;
                edgePixels[3] += top ? 1 : 0;
            }
        }
        EXPECT_GT(coloredPixels, 20);
        for (const int count : edgePixels) {
            EXPECT_GE(count, 6);
        }

        framebuffer.Clear(glm::vec4{0.0F});
        renderer.ResetStatistics();
        lines.Flush(renderer, glm::mat4{1.0F});
        EXPECT_EQ(renderer.GetStatistics().DrawCalls, 0);
        glGetTextureImage(framebuffer.GetColorAttachmentRendererID(), 0, GL_RGBA, GL_UNSIGNED_BYTE,
                          static_cast<GLsizei>(sizeof(pixels)), pixels.data());
        EXPECT_EQ(pixels, (std::array<GLubyte, 32 * 32 * 4>{}));
        Framebuffer::Unbind();
    }

    TEST_F(FramebufferTests, SelectionBoxPreservesMeshAndBackgroundPickingPixels) {
        Renderer renderer;
        LineRenderer lines;
        const Framebuffer framebuffer{{32, 32, true}};
        const Mesh mesh{CreateTriangleData()};
        const Shader shader = CreateMeshShader();
        framebuffer.Bind();
        framebuffer.Clear(glm::vec4{0.0F});
        framebuffer.SetPickingOutputEnabled(true);
        shader.SetMatrix4("u_ViewProjection", glm::mat4{1.0F});
        shader.SetMatrix4("u_Model", glm::mat4{1.0F});
        shader.SetUInt("u_PickingID", 42);
        renderer.DrawIndexed(shader, mesh.GetVertexArray(), PrimitiveTopology::Triangles);
        std::array<std::uint32_t, 32 * 32> before{};
        const GLuint pickingTexture = Attachment(framebuffer, GL_COLOR_ATTACHMENT1);
        glGetTextureImage(pickingTexture, 0, GL_RED_INTEGER, GL_UNSIGNED_INT,
                          static_cast<GLsizei>(sizeof(before)), before.data());
        ASSERT_EQ(framebuffer.ReadPickingID(16, 16), 42);
        ASSERT_EQ(framebuffer.ReadPickingID(0, 0), 0);

        framebuffer.SetPickingOutputEnabled(false);
        renderer.ResetStatistics();
        lines.AddBoundingBox({.Minimum = {-0.9F, -0.9F, -0.2F}, .Maximum = {0.9F, 0.9F, -0.1F}},
                             glm::mat4{1.0F}, glm::vec3{1.0F, 0.5F, 0.0F});
        lines.Flush(renderer, glm::mat4{1.0F});
        EXPECT_EQ(renderer.GetStatistics().DrawCalls, 1);
        std::array<std::uint32_t, 32 * 32> after{};
        glGetTextureImage(pickingTexture, 0, GL_RED_INTEGER, GL_UNSIGNED_INT,
                          static_cast<GLsizei>(sizeof(after)), after.data());

        EXPECT_EQ(after, before);
        Framebuffer::Unbind();
    }

    TEST_F(FramebufferTests, DestructionReleasesFramebufferAndAllAttachments) {
        GLuint framebufferID = 0;
        GLuint colorID = 0;
        GLuint pickingID = 0;
        GLuint depthID = 0;
        {
            const Framebuffer framebuffer{{4, 3, true}};
            framebufferID = framebuffer.GetRendererID();
            colorID = Attachment(framebuffer, GL_COLOR_ATTACHMENT0);
            pickingID = Attachment(framebuffer, GL_COLOR_ATTACHMENT1);
            depthID = Attachment(framebuffer, GL_DEPTH_ATTACHMENT);
            EXPECT_EQ(glIsFramebuffer(framebufferID), GL_TRUE);
            EXPECT_EQ(glIsTexture(colorID), GL_TRUE);
            EXPECT_EQ(glIsTexture(pickingID), GL_TRUE);
            EXPECT_EQ(glIsRenderbuffer(depthID), GL_TRUE);
        }

        EXPECT_EQ(glIsFramebuffer(framebufferID), GL_FALSE);
        EXPECT_EQ(glIsTexture(colorID), GL_FALSE);
        EXPECT_EQ(glIsTexture(pickingID), GL_FALSE);
        EXPECT_EQ(glIsRenderbuffer(depthID), GL_FALSE);
    }
}
