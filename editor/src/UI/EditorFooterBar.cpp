#include "ProjectLight/Editor/UI/EditorFooterBar.h"

#include <filesystem>
#include <imgui.h>
#include <imgui_internal.h>
#include <optional>
#include <string>

namespace ProjectLight
{
    void DrawEditorFooterBar(const std::optional<std::filesystem::path>& scenePath,
                             bool sceneDirty) {
        constexpr ImGuiWindowFlags flags = ImGuiWindowFlags_NoScrollbar |
                                           ImGuiWindowFlags_NoSavedSettings |
                                           ImGuiWindowFlags_NoInputs;

        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{8.0F, 2.0F});

        if (ImGui::BeginViewportSideBar("##EditorFooterBar", ImGui::GetMainViewport(),
                                        ImGuiDir_Down, ImGui::GetFrameHeight(), flags)) {
            const std::string sceneName = scenePath ? scenePath->filename().string() : "Untitled";

            ImGui::Text("Scene: %s", sceneName.c_str());
            ImGui::SameLine(0.0F, 16.0F);
            ImGui::TextDisabled("|");
            ImGui::SameLine(0.0F, 16.0F);

            if (sceneDirty) {
                ImGui::TextUnformatted("* Unsaved changes");
            } else if (scenePath) {
                ImGui::TextUnformatted("Saved");
            } else {
                ImGui::TextUnformatted("Not saved");
            }
        }

        ImGui::End();
        ImGui::PopStyleVar();
    }
}
