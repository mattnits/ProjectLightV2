#include "ProjectLight/Editor/Panels/HierarchyPanel.h"

#include <cstddef>
#include <imgui.h>
#include <string>

#include "ProjectLight/Scene/Entity.h"
#include "ProjectLight/Scene/Scene.h"

namespace ProjectLight
{
    bool HierarchyPanel::OnImGuiRender(Scene& scene, Entity& selectedEntity,
                                       Entity& entityToDuplicate, HierarchyCreateKind& createKind) {
        bool sceneChanged = false;
        entityToDuplicate = {};
        createKind = HierarchyCreateKind::None;
        Entity entityToDelete;
        if (ImGui::Begin("Hierarchy")) {
            scene.ForEachRootEntity([&](Entity entity) {
                DrawEntityNode(scene, entity, selectedEntity, entityToDelete, entityToDuplicate);
            });
            if (ImGui::IsWindowHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left) &&
                !ImGui::IsAnyItemHovered()) {
                selectedEntity = {};
            }
            const ImGuiPopupFlags popupFlags =
                ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems;

            if (ImGui::BeginPopupContextWindow("HierarchyContext", popupFlags)) {
                if (ImGui::MenuItem("Empty Entity")) {
                    createKind = HierarchyCreateKind::EmptyEntity;
                }

                if (ImGui::BeginMenu("Primitives")) {
                    if (ImGui::MenuItem("Cube")) {
                        createKind = HierarchyCreateKind::Cube;
                    }
                    if (ImGui::MenuItem("Plane")) {
                        createKind = HierarchyCreateKind::Plane;
                    }
                    if (ImGui::MenuItem("Cone")) {
                        createKind = HierarchyCreateKind::Cone;
                    }
                    if (ImGui::MenuItem("Sphere")) {
                        createKind = HierarchyCreateKind::Sphere;
                    }
                    ImGui::EndMenu();
                }

                ImGui::EndPopup();
            }
        }

        ImGui::End();

        if (scene.IsValid(entityToDelete)) {
            const bool destroyed = scene.DestroyEntity(entityToDelete);
            if (destroyed && !scene.IsValid(selectedEntity)) {
                selectedEntity = {};
            }

            return sceneChanged || destroyed;
        }

        return sceneChanged;
    }

    void HierarchyPanel::DrawEntityNode(Scene& scene, Entity entity, Entity& selectedEntity,
                                        Entity& entityToDelete, Entity& entityToDuplicate) {
        const std::string& name = scene.GetEntityName(entity);
        const std::string nodeID = std::to_string(scene.GetEntityUUID(entity).GetValue());
        const std::size_t childCount = scene.GetChildCount(entity);
        const bool hasChildren = childCount > 0;
        ImGuiTreeNodeFlags flags =
            ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;

        if (!hasChildren) {
            flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
        }

        if (entity == selectedEntity) {
            flags |= ImGuiTreeNodeFlags_Selected;
        }

        const bool isOpen = ImGui::TreeNodeEx(nodeID.c_str(), flags, "%s", name.c_str());

        if (ImGui::IsItemClicked(ImGuiMouseButton_Left) && !ImGui::IsItemToggledOpen()) {
            selectedEntity = entity;
        }

        if (ImGui::BeginPopupContextItem()) {
            if (ImGui::MenuItem("Delete Entity")) {
                entityToDelete = entity;
            }
            if (ImGui::MenuItem("Duplicate Entity")) {
                entityToDuplicate = entity;
            }

            ImGui::EndPopup();
        }

        if (isOpen && hasChildren) {
            for (std::size_t index = 0; index < childCount; ++index) {
                DrawEntityNode(scene, scene.GetChild(entity, index), selectedEntity, entityToDelete,
                               entityToDuplicate);
            }

            ImGui::TreePop();
        }
    }
}
