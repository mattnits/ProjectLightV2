#include "ProjectLight/Editor/Panels/InspectorPanel.h"

#include <ProjectLight/Scene/Components/TransformComponent.h>
#include <glm/gtc/type_ptr.hpp>
#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>
#include <string>

#include "ProjectLight/Core/Log.h"
#include "ProjectLight/Core/UUID.h"
#include "ProjectLight/Editor/History/EditHistory.h"
#include "ProjectLight/Editor/History/EntityTarget.h"
#include "ProjectLight/Editor/History/MeshVisibilityEdit.h"
#include "ProjectLight/Scene/Components/MeshRendererComponent.h"
#include "ProjectLight/Scene/Entity.h"
#include "ProjectLight/Scene/Scene.h"

namespace ProjectLight
{
    void InspectorPanel::OnImGuiRender(Scene& scene, Entity entity, EditHistory& history) {
        if (!history.HasActiveEdit()) {
            m_ActiveControl.clear();
        }
        if (ImGui::Begin("Inspector")) {
            ImGui::BeginDisabled(!history.CanUndo());

            if (ImGui::Button("Undo")) {
                if (!history.Undo(scene)) {
                    Log::Warn("Could not undo edit");
                }
            }

            ImGui::EndDisabled();
            ImGui::SameLine();
            ImGui::BeginDisabled(!history.CanRedo());

            if (ImGui::Button("Redo")) {
                if (!history.Redo(scene)) {
                    Log::Warn("Could not redo edit");
                }
            }

            ImGui::EndDisabled();
            ImGui::Separator();

            if (scene.IsValid(entity)) {
                const std::string uuid = std::to_string(scene.GetEntityUUID(entity).GetValue());
                ImGui::PushID(uuid.c_str());
                DrawNameControl(scene, entity, history);
                ImGui::Separator();

                if (ImGui::CollapsingHeader("Transform", ImGuiTreeNodeFlags_DefaultOpen)) {
                    TransformComponent& transform = scene.GetEntityTransform(entity);
                    DrawTransformControl("Translation", transform.Translation, scene, entity,
                                         history);
                    DrawTransformControl("Rotation", transform.Rotation, scene, entity, history);
                    DrawTransformControl("Scale", transform.Scale, scene, entity, history);
                }

                if (scene.HasComponent<MeshRendererComponent>(entity)) {
                    if (ImGui::CollapsingHeader("Mesh Renderer", ImGuiTreeNodeFlags_DefaultOpen)) {
                        MeshRendererComponent& meshRenderer =
                            scene.GetComponent<MeshRendererComponent>(entity);

                        ImGui::BeginDisabled(history.HasActiveEdit());

                        const bool before = meshRenderer.IsVisible;
                        ImGui::AlignTextToFramePadding();
                        ImGui::TextUnformatted("Visible");
                        ImGui::SameLine(110.0F);
                        if (ImGui::Checkbox("##Visible", &meshRenderer.IsVisible)) {
                            history.RecordAppliedEdit(MeshVisibilityEdit{
                                .Target =
                                    EntityTarget{
                                        .Owner = &scene,
                                        .ID = scene.GetEntityUUID(entity),
                                    },
                                .Before = before,
                                .After = meshRenderer.IsVisible,
                            });
                        }
                        ImGui::EndDisabled();

                        ImGui::Text("Mesh: %s",
                                    meshRenderer.MeshResource != nullptr ? "Assigned" : "None");
                    }
                }

                ImGui::PopID();
            } else {
                ImGui::TextDisabled("No entity selected");
            }
        }

        ImGui::End();

        if (!m_ActiveControl.empty() && history.HasActiveEdit() && !ImGui::IsAnyItemActive()) {
            if (history.CommitEdit(scene)) {
                m_ActiveControl.clear();
            } else {
                Log::Warn("Could not finish edit");
            }
        }
    }

    void InspectorPanel::DrawTransformControl(const char* label, glm::vec3& value, Scene& scene,
                                              Entity entity, EditHistory& history) {
        ImGui::PushID(label);
        const bool anotherControlIsEditing = history.HasActiveEdit() && m_ActiveControl != label;
        ImGui::BeginDisabled(anotherControlIsEditing);
        const TransformComponent before = scene.GetEntityTransform(entity);
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(label);
        ImGui::SameLine(110.0F);
        ImGui::SetNextItemWidth(-1.0F);
        ImGui::DragFloat3("##Value", glm::value_ptr(value), 0.1F);

        if (ImGui::IsItemActivated() && !history.HasActiveEdit()) {
            if (history.BeginEdit(scene, entity, before)) {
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
        ImGui::PopID();
    }

    void InspectorPanel::DrawNameControl(Scene& scene, Entity entity, EditHistory& history) {
        ImGui::PushID("Name");
        const bool anotherControlIsEditing = history.HasActiveEdit() && m_ActiveControl != "Name";
        ImGui::BeginDisabled(anotherControlIsEditing);

        const std::string before = scene.GetEntityName(entity);
        std::string buffer = before;
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted("Name");
        ImGui::SameLine(110.0F);
        ImGui::SetNextItemWidth(-1.0F);
        const bool changed = ImGui::InputText("##Value", &buffer);

        if (ImGui::IsItemActivated() && !history.HasActiveEdit()) {
            if (history.BeginEdit(scene, entity, before)) {
                m_ActiveControl = "Name";
            } else {
                Log::Warn("Could not begin name edit");
            }
        }

        const bool ownsActiveEdit = history.HasActiveEdit() && m_ActiveControl == "Name";
        if (ownsActiveEdit && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
            if (history.CancelEdit(scene)) {
                m_ActiveControl.clear();
            } else {
                Log::Warn("Could not cancel name edit");
            }
        } else {
            if (changed && ownsActiveEdit) {
                scene.SetEntityName(entity, buffer);
            }

            if (ownsActiveEdit && ImGui::IsItemDeactivated() && !ImGui::IsItemActive()) {
                if (history.CommitEdit(scene)) {
                    m_ActiveControl.clear();
                } else {
                    Log::Warn("Could not commit name edit");
                }
            }
        }

        ImGui::EndDisabled();
        ImGui::PopID();
    }
}
