#include <cstddef>
#include <gtest/gtest.h>
#include <imgui.h>
#include <imgui_internal.h>

#include "ProjectLight/Editor/Panels/HierarchyPanel.h"
#include "ProjectLight/Scene/Entity.h"
#include "ProjectLight/Scene/Scene.h"

namespace ProjectLight
{
    namespace
    {
        class HierarchyPanelTests : public ::testing::Test
        {
        protected:
            void SetUp() override {
                ImGui::CreateContext();
                ImGuiIO& io = ImGui::GetIO();
                io.IniFilename = nullptr;
                io.DisplaySize = {640.0F, 480.0F};
                io.DeltaTime = 1.0F / 60.0F;
                ASSERT_TRUE(io.Fonts->Build());
            }

            void TearDown() override {
                ImGui::DestroyContext();
            }

            bool DrawFrame(Scene& scene, Entity& selected, ImVec2 mousePosition,
                           bool leftButtonDown, bool rightButtonDown = false) {
                ImGuiIO& io = ImGui::GetIO();
                io.AddMousePosEvent(mousePosition.x, mousePosition.y);
                io.AddMouseButtonEvent(ImGuiMouseButton_Left, leftButtonDown);
                io.AddMouseButtonEvent(ImGuiMouseButton_Right, rightButtonDown);

                ImGui::NewFrame();
                ImGui::SetNextWindowPos({20.0F, 20.0F}, ImGuiCond_Always);
                ImGui::SetNextWindowSize({300.0F, 300.0F}, ImGuiCond_Always);
                Entity duplicateRequest;
                const bool destroyed =
                    m_Panel.OnImGuiRender(scene, selected, duplicateRequest, m_LastCreateKind);
                EXPECT_FALSE(duplicateRequest.IsValid());
                ImGui::Render();
                return destroyed;
            }

            HierarchyPanel m_Panel;
            HierarchyCreateKind m_LastCreateKind = HierarchyCreateKind::None;
        };
    }

    TEST_F(HierarchyPanelTests, ClickingEntityRowSelectsThatEntity) {
        Scene scene;
        const Entity entity = scene.CreateEntity("Entity");
        Entity selected;

        DrawFrame(scene, selected, {0.0F, 0.0F}, false);
        EXPECT_FALSE(selected.IsValid());
        const ImGuiWindow* window = ImGui::FindWindowByName("Hierarchy");
        ASSERT_NE(window, nullptr);
        const ImVec2 row{window->DC.CursorStartPos.x + 50.0F,
                         window->DC.CursorStartPos.y + ImGui::GetTextLineHeight() * 0.5F};

        DrawFrame(scene, selected, row, true);
        EXPECT_EQ(selected, entity);
    }

    TEST_F(HierarchyPanelTests, ClickingHierarchyBackgroundClearsSelection) {
        Scene scene;
        const Entity entity = scene.CreateEntity("Selected");
        Entity selected = entity;

        DrawFrame(scene, selected, {0.0F, 0.0F}, false);
        const ImGuiWindow* window = ImGui::FindWindowByName("Hierarchy");
        ASSERT_NE(window, nullptr);
        const ImVec2 background{window->InnerRect.Min.x + 20.0F,
                                (window->InnerRect.Min.y + window->InnerRect.Max.y) * 0.5F};

        DrawFrame(scene, selected, background, false);
        EXPECT_EQ(selected, entity);
        DrawFrame(scene, selected, background, true);
        EXPECT_FALSE(selected.IsValid());
        EXPECT_TRUE(scene.IsValid(entity));
    }

    TEST_F(HierarchyPanelTests, DeletingParentClearsSelectedChild) {
        Scene scene;
        const Entity parent = scene.CreateEntity("Parent");
        const Entity child = scene.CreateEntity("Child");
        ASSERT_TRUE(scene.SetParent(child, parent));
        Entity selected = child;

        DrawFrame(scene, selected, {0.0F, 0.0F}, false);
        const ImGuiWindow* hierarchy = ImGui::FindWindowByName("Hierarchy");
        ASSERT_NE(hierarchy, nullptr);
        const ImVec2 parentRow{hierarchy->DC.CursorStartPos.x + 50.0F,
                               hierarchy->DC.CursorStartPos.y + ImGui::GetTextLineHeight() * 0.5F};

        DrawFrame(scene, selected, parentRow, false);
        DrawFrame(scene, selected, parentRow, false, true);
        DrawFrame(scene, selected, parentRow, false);

        const ImGuiContext* context = ImGui::GetCurrentContext();
        ASSERT_FALSE(context->OpenPopupStack.empty());
        const ImGuiWindow* popup = context->OpenPopupStack.back().Window;
        ASSERT_NE(popup, nullptr);
        const ImVec2 deleteItem{popup->DC.CursorStartPos.x + 40.0F,
                                popup->DC.CursorStartPos.y + ImGui::GetTextLineHeight() * 0.5F};

        DrawFrame(scene, selected, deleteItem, false);
        DrawFrame(scene, selected, deleteItem, true);
        const bool destroyed = DrawFrame(scene, selected, deleteItem, false);

        EXPECT_TRUE(destroyed);
        EXPECT_FALSE(scene.IsValid(parent));
        EXPECT_FALSE(scene.IsValid(child));
        EXPECT_FALSE(selected.IsValid());
    }

    TEST_F(HierarchyPanelTests, ClickingEmptyEntityReportsCreateRequest) {
        Scene scene;
        Entity selected;

        EXPECT_FALSE(DrawFrame(scene, selected, {0.0F, 0.0F}, false));
        const ImGuiWindow* hierarchy = ImGui::FindWindowByName("Hierarchy");
        ASSERT_NE(hierarchy, nullptr);
        const ImVec2 background{hierarchy->InnerRect.Min.x + 20.0F,
                                (hierarchy->InnerRect.Min.y + hierarchy->InnerRect.Max.y) * 0.5F};

        EXPECT_FALSE(DrawFrame(scene, selected, background, false));
        EXPECT_FALSE(DrawFrame(scene, selected, background, false, true));
        EXPECT_FALSE(DrawFrame(scene, selected, background, false));

        const ImGuiContext* context = ImGui::GetCurrentContext();
        ASSERT_FALSE(context->OpenPopupStack.empty());
        const ImGuiWindow* popup = context->OpenPopupStack.back().Window;
        ASSERT_NE(popup, nullptr);
        const ImVec2 createItem{popup->DC.CursorStartPos.x + 40.0F,
                                popup->DC.CursorStartPos.y + ImGui::GetTextLineHeight() * 0.5F};

        EXPECT_FALSE(DrawFrame(scene, selected, createItem, false));
        EXPECT_FALSE(DrawFrame(scene, selected, createItem, true));
        EXPECT_FALSE(DrawFrame(scene, selected, createItem, false));
        EXPECT_EQ(m_LastCreateKind, HierarchyCreateKind::EmptyEntity);

        std::size_t rootCount = 0;
        scene.ForEachRootEntity([&](Entity) { ++rootCount; });
        EXPECT_EQ(rootCount, 0U);
    }
}
