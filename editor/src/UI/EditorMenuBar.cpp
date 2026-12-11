#include "ProjectLight/Editor/UI/EditorMenuBar.h"

#include <imgui.h>

namespace ProjectLight
{
    EditorMenuAction DrawEditorMenuBar(bool sceneDirty) {
        EditorMenuAction action = EditorMenuAction::None;

        if (ImGui::BeginMainMenuBar()) {
            if (ImGui::BeginMenu("File")) {
                if (ImGui::MenuItem("New Scene")) {
                    action = EditorMenuAction::NewScene;
                }
                if (ImGui::MenuItem("Save")) {
                    action = EditorMenuAction::SaveScene;
                }
                if (ImGui::MenuItem("Save As")) {
                    action = EditorMenuAction::SaveSceneAs;
                }
                if (ImGui::MenuItem("Open Scene")) {
                    action = EditorMenuAction::OpenScene;
                }
                ImGui::EndMenu();
            }
            if (sceneDirty) {
                ImGui::TextUnformatted("* Unsaved changes");
            }
            ImGui::EndMainMenuBar();
        }

        return action;
    }
}
