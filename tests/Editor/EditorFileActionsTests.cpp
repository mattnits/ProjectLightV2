#include <chrono>
#include <filesystem>
#include <gtest/gtest.h>
#include <imgui.h>
#include <memory>
#include <string>
#include <system_error>

#include "ProjectLight/Assets/ProjectPath.h"
#include "ProjectLight/Editor/UI/EditorMenuActions/EditorFileActions.h"
#include "ProjectLight/Scene/Entity.h"
#include "ProjectLight/Scene/Scene.h"

namespace ProjectLight
{
    namespace
    {
        namespace fs = std::filesystem;

        class EditorFileActionsTests : public ::testing::Test
        {
        protected:
            void SetUp() override {
                const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
                m_TempRoot = fs::path{::testing::TempDir()} /
                             ("ProjectLight_EditorFileActionsTests_" + std::to_string(stamp));
                ASSERT_TRUE(fs::create_directories(m_TempRoot / "Project" / "Assets"));
                m_Actions = std::make_unique<EditorFileActions>(
                    ProjectPaths{m_TempRoot / "Project", "Assets"});

                ImGui::CreateContext();
                ImGuiIO& io = ImGui::GetIO();
                io.IniFilename = nullptr;
                io.DisplaySize = {640.0F, 480.0F};
                io.DeltaTime = 1.0F / 60.0F;
                ASSERT_TRUE(io.Fonts->Build());
            }

            void TearDown() override {
                if (ImGui::GetCurrentContext() != nullptr) {
                    ImGui::DestroyContext();
                }

                m_Actions.reset();
                std::error_code error;
                fs::remove_all(m_TempRoot, error);
                EXPECT_FALSE(error) << error.message();
            }

            std::unique_ptr<Scene> DrawFrame(EditorMenuAction action, const Scene& scene,
                                             const char* expectedPopup, bool& popupOpen) {
                ImGui::NewFrame();
                ImGui::Begin("Test Host");
                auto replacement = m_Actions->OnImGuiRender(action, scene, {});
                popupOpen = ImGui::IsPopupOpen(expectedPopup);
                ImGui::End();
                ImGui::Render();
                return replacement;
            }

            fs::path m_TempRoot;
            std::unique_ptr<EditorFileActions> m_Actions;
        };
    }

    TEST_F(EditorFileActionsTests, NewSceneWaitsForCreateConfirmation) {
        Scene scene;
        const Entity entity = scene.CreateEntity("Keep Me");
        bool popupOpen = false;

        const auto replacement =
            DrawFrame(EditorMenuAction::NewScene, scene, "Create New Scene", popupOpen);

        EXPECT_TRUE(popupOpen);
        EXPECT_EQ(replacement, nullptr);
        EXPECT_TRUE(scene.IsValid(entity));
    }

    TEST_F(EditorFileActionsTests, OpenSceneWaitsForFileSelection) {
        Scene scene;
        const Entity entity = scene.CreateEntity("Keep Me");
        bool popupOpen = false;

        const auto replacement =
            DrawFrame(EditorMenuAction::OpenScene, scene, "Open Scene", popupOpen);

        EXPECT_TRUE(popupOpen);
        EXPECT_EQ(replacement, nullptr);
        EXPECT_TRUE(scene.IsValid(entity));
    }

    TEST_F(EditorFileActionsTests, SaveWithoutCurrentPathOpensSaveAs) {
        Scene scene;
        bool popupOpen = false;

        const auto replacement =
            DrawFrame(EditorMenuAction::SaveScene, scene, "Save Scene As", popupOpen);

        EXPECT_TRUE(popupOpen);
        EXPECT_EQ(replacement, nullptr);
        EXPECT_TRUE(fs::is_empty(m_TempRoot / "Project" / "Assets"));
    }
}
