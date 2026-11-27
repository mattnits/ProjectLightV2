#include "ProjectLight/Editor/Panels/InspectorPanel.h"

#include <ProjectLight/Scene/Components/TransformComponent.h>
#include <glm/gtc/type_ptr.hpp>
#include <imgui.h>

#include "ProjectLight/Core/Log.h"
#include "ProjectLight/Editor/History/TransformHistory.h"
#include "ProjectLight/Scene/Entity.h"
#include "ProjectLight/Scene/Scene.h"

namespace ProjectLight
{
    void InspectorPanel::OnImGuiRender(Scene& scene, Entity entity, TransformHistory& history) {
        if (ImGui::Begin("Inspector")) {
            ImGui::Text("ProjectLight Editor");
            ImGui::Separator();

            ImGui::BeginDisabled(!history.CanUndo());

            if (ImGui::Button("Undo")) {
                if (!history.Undo(scene)) {
                    Log::Warn("Could not undo transform edit");
                }
            }

            ImGui::EndDisabled();

            ImGui::SameLine();

            ImGui::BeginDisabled(!history.CanRedo());

            if (ImGui::Button("Redo")) {
                if (!history.Redo(scene)) {
                    Log::Warn("Could not redo transform edit");
                }
            }

            ImGui::EndDisabled();

            ImGui::Separator();

            if (scene.IsValid(entity)) {
                TransformComponent& transform = scene.GetEntityTransform(entity);

                DrawTransformControl("Translation", transform.Translation, scene, entity, history);
                DrawTransformControl("Rotation", transform.Rotation, scene, entity, history);
                DrawTransformControl("Scale", transform.Scale, scene, entity, history);

            } else {
                ImGui::TextDisabled("No entity selected");
            }
        }

        ImGui::End();

        if (history.HasActiveEdit() && !ImGui::IsAnyItemActive()) {
            if (history.CommitEdit(scene)) {
                m_ActiveControl.clear();
            } else {
                Log::Warn("Could not finish transform edit");
            }
        }
    }

    void InspectorPanel::DrawTransformControl(const char* label, glm::vec3& value, Scene& scene,
                                              Entity entity, TransformHistory& history) {

        const bool anotherControlIsEditing = history.HasActiveEdit() && m_ActiveControl != label;
        ImGui::BeginDisabled(anotherControlIsEditing);
        const TransformComponent before = scene.GetEntityTransform(entity);
        ImGui::DragFloat3(label, glm::value_ptr(value), 0.1F);

        if (ImGui::IsItemActivated() && !history.HasActiveEdit()) {
            if (history.BeginEdit(entity, before)) {
                m_ActiveControl = label;
            } else {
                Log::Warn("Could not begin {} edit", label);
            }
        }

        const bool ownsActiveEdit = history.HasActiveEdit() && m_ActiveControl == label;

        if (ownsActiveEdit && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
            if (history.CancelEdit(scene)) {
                m_ActiveControl.clear();
            } else {
                Log::Warn("Could not cancel {} edit", label);
            }
        } else if (ownsActiveEdit && ImGui::IsItemDeactivated() && !ImGui::IsItemActive()) {
            if (history.CommitEdit(scene)) {
                m_ActiveControl.clear();
            } else {
                Log::Warn("Could not commit {} edit", label);
            }
        }

        ImGui::EndDisabled();
    }
}
