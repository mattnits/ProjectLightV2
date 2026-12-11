#include "ProjectLight/Editor/UI/EditorMenuActions/EditorFileActions.h"

#include <filesystem>
#include <imgui.h>
#include <memory>
#include <misc/cpp/imgui_stdlib.h>
#include <optional>
#include <string>
#include <system_error>
#include <utility>

#include "ProjectLight/Editor/Assets/EditorScenePaths.h"
#include "ProjectLight/Scene/Scene.h"
#include "ProjectLight/Scene/SceneSerializer.h"

namespace ProjectLight
{
    EditorFileActions::EditorFileActions(ProjectPaths paths) : m_ProjectPaths(std::move(paths)) {}

    std::unique_ptr<Scene>
    EditorFileActions::OpenExistingScene(const std::filesystem::path& relativePath,
                                         std::string& error) {
        namespace fs = std::filesystem;
        error.clear();

        try {
            const auto path = m_ProjectPaths.ResolveAssetPath(relativePath);
            if (!path) {
                error = "Scene path must stay inside Assets.";
                return nullptr;
            }

            std::error_code fileError;
            const bool exists = fs::exists(*path, fileError);
            if (fileError) {
                error = "Could not inspect scene: " + fileError.message();
                return nullptr;
            }
            if (!exists) {
                return nullptr;
            }

            std::unique_ptr<Scene> scene = SceneSerializer::Load(*path, error);
            if (scene) {
                m_ScenePath = *path;
            }
            return scene;
        } catch (const fs::filesystem_error& exception) {
            error = exception.what();
            return nullptr;
        }
    }

    const std::optional<std::filesystem::path>& EditorFileActions::GetScenePath() const noexcept {
        return m_ScenePath;
    }

    std::unique_ptr<Scene> EditorFileActions::OnImGuiRender(EditorMenuAction action,
                                                            const Scene& activeScene) {
        m_SceneSavedThisFrame = false;
        HandleSave(action, activeScene);

        std::unique_ptr<Scene> replacement = DrawNew(action);
        if (auto openedScene = DrawOpen(action)) {
            replacement = std::move(openedScene);
        }

        DrawSaveAs(action, activeScene);
        DrawFailure();
        return replacement;
    }

    bool EditorFileActions::WasSceneSavedThisFrame() const noexcept {
        return m_SceneSavedThisFrame;
    }

    std::unique_ptr<Scene> EditorFileActions::DrawNew(EditorMenuAction action) {
        if (action == EditorMenuAction::NewScene) {
            ImGui::OpenPopup("Create New Scene");
        }
        if (!ImGui::BeginPopupModal("Create New Scene", nullptr,
                                    ImGuiWindowFlags_AlwaysAutoResize)) {
            return {};
        }

        ImGui::TextUnformatted("Discard the current scene and create a new one?");
        std::unique_ptr<Scene> replacement;
        if (ImGui::Button("Create")) {
            replacement = std::make_unique<Scene>();
            m_ScenePath.reset();
            ImGui::CloseCurrentPopup();
        }

        ImGui::SameLine();
        if (ImGui::Button("Cancel")) {
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
        return replacement;
    }

    bool EditorFileActions::SaveTo(const Scene& scene, const std::filesystem::path& path) {
        m_Error.clear();
        if (!SceneSerializer::Save(scene, path, m_Error)) {
            return false;
        }

        m_ScenePath = path;
        m_SceneSavedThisFrame = true;
        return true;
    }

    void EditorFileActions::HandleSave(EditorMenuAction& action, const Scene& activeScene) {
        if (action != EditorMenuAction::SaveScene) {
            return;
        }
        if (!m_ScenePath) {
            action = EditorMenuAction::SaveSceneAs;
            return;
        }

        const std::filesystem::path path = *m_ScenePath;
        if (!SaveTo(activeScene, path)) {
            ImGui::OpenPopup("Save Failed");
        }
    }

    bool EditorFileActions::TrySaveAs(const Scene& scene) {
        namespace fs = std::filesystem;
        const auto path = ResolveScenePathFromInput();
        if (!path) {
            return false;
        }

        try {
            std::error_code fileError;
            const bool exists = fs::exists(*path, fileError);
            if (fileError) {
                m_Error = "Could not inspect scene file: " + fileError.message();
                return false;
            }

            if (exists && (!m_ScenePath || *path != *m_ScenePath)) {
                m_Error = "A scene with this name already exists.";
                return false;
            }

            return SaveTo(scene, *path);
        } catch (const fs::filesystem_error& exception) {
            m_Error = exception.what();
            return false;
        }
    }

    void EditorFileActions::DrawSaveAs(EditorMenuAction action, const Scene& activeScene) {
        if (action == EditorMenuAction::SaveSceneAs) {
            m_Input = m_ScenePath ? m_ScenePath->stem().string() : "Untitled";
            m_Error.clear();
            ImGui::OpenPopup("Save Scene As");
        }
        if (!ImGui::BeginPopupModal("Save Scene As", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            return;
        }

        const std::filesystem::path folder =
            m_ProjectPaths.GetAssetRoot() / EditorScenePaths::ScenesDirectory;
        ImGui::TextWrapped("Folder: %s", folder.string().c_str());

        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted("name:");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(220.0F);
        ImGui::InputText("##SceneName", &m_Input);
        ImGui::TextDisabled(".plscene will be added if omitted");

        if (!m_Error.empty()) {
            ImGui::TextWrapped("%s", m_Error.c_str());
        }
        if (ImGui::Button("Save") && TrySaveAs(activeScene)) {
            ImGui::CloseCurrentPopup();
        }

        ImGui::SameLine();
        if (ImGui::Button("Cancel")) {
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }

    std::optional<std::filesystem::path> EditorFileActions::ResolveScenePathFromInput() {
        namespace fs = std::filesystem;
        m_Error.clear();

        const fs::path name{m_Input};
        if (name.empty() || name == "." || name == ".." || name.has_root_path() ||
            name.has_parent_path()) {
            m_Error = "Enter a file name without folders.";
            return std::nullopt;
        }
        fs::path fileName = name;
        if (fileName.extension() != ".plscene") {
            fileName += ".plscene";
        }

        try {
            const auto path = m_ProjectPaths.ResolveAssetPath(
                std::filesystem::path{EditorScenePaths::ScenesDirectory} / fileName);
            if (!path) {
                m_Error = "Scene path must stay inside the Assets folder.";
            }
            return path;
        } catch (const fs::filesystem_error& exception) {
            m_Error = exception.what();
            return std::nullopt;
        }
    }

    std::unique_ptr<Scene> EditorFileActions::TryOpen() {
        namespace fs = std::filesystem;
        const auto path = ResolveScenePathFromInput();
        if (!path) {
            return {};
        }

        std::error_code fileError;
        const bool exists = fs::exists(*path, fileError);
        if (fileError) {
            m_Error = "Could not inspect scene file: " + fileError.message();
            return {};
        }
        if (!exists) {
            m_Error = "Scene file does not exist.";
            return {};
        }

        const bool regularFile = fs::is_regular_file(*path, fileError);
        if (fileError) {
            m_Error = "Could not inspect scene file: " + fileError.message();
            return {};
        }
        if (!regularFile) {
            m_Error = "Scene path is not a regular file.";
            return {};
        }

        std::unique_ptr<Scene> replacement = SceneSerializer::Load(*path, m_Error);
        if (!replacement) {
            return {};
        }

        m_ScenePath = *path;
        return replacement;
    }

    std::unique_ptr<Scene> EditorFileActions::DrawOpen(EditorMenuAction action) {
        if (action == EditorMenuAction::OpenScene) {
            m_Input.clear();
            m_Error.clear();
            ImGui::OpenPopup("Open Scene");
        }
        if (!ImGui::BeginPopupModal("Open Scene", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            return {};
        }

        const std::filesystem::path folder =
            m_ProjectPaths.GetAssetRoot() / EditorScenePaths::ScenesDirectory;
        ImGui::TextWrapped("Folder: %s", folder.string().c_str());
        ImGui::TextWrapped("Opening replaces the current scene and discards unsaved edits.");

        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted("name:");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(220.0F);
        ImGui::InputText("##OpenSceneName", &m_Input);
        ImGui::TextDisabled(".plscene will be added if omitted");

        if (!m_Error.empty()) {
            ImGui::TextWrapped("%s", m_Error.c_str());
        }

        std::unique_ptr<Scene> replacement;
        if (ImGui::Button("Open")) {
            replacement = TryOpen();
            if (replacement) {
                ImGui::CloseCurrentPopup();
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) {
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
        return replacement;
    }

    void EditorFileActions::DrawFailure() {
        if (!ImGui::BeginPopupModal("Save Failed", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            return;
        }

        ImGui::TextWrapped("%s", m_Error.c_str());

        if (ImGui::Button("OK")) {
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}
