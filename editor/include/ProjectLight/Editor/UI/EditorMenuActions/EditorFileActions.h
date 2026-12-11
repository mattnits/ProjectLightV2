#pragma once

#include <filesystem>
#include <memory>
#include <optional>
#include <string>

#include "ProjectLight/Assets/ProjectPath.h"
#include "ProjectLight/Editor/UI/EditorMenuBar.h"

namespace ProjectLight
{
    class Scene;

    class EditorFileActions
    {
    public:
        explicit EditorFileActions(ProjectPaths paths);

        [[nodiscard]] std::unique_ptr<Scene>
        OpenExistingScene(const std::filesystem::path& relativePath, std::string& error);
        // Returns a replacement scene only when New or Open succeeds.
        [[nodiscard]] std::unique_ptr<Scene> OnImGuiRender(EditorMenuAction action,
                                                           const Scene& activeScene);
        [[nodiscard]] bool WasSceneSavedThisFrame() const noexcept;
        [[nodiscard]] const std::optional<std::filesystem::path>& GetScenePath() const noexcept;

    private:
        [[nodiscard]] std::unique_ptr<Scene> DrawNew(EditorMenuAction action);
        [[nodiscard]] bool SaveTo(const Scene& scene, const std::filesystem::path& path);
        void HandleSave(EditorMenuAction& action, const Scene& activeScene);
        [[nodiscard]] bool TrySaveAs(const Scene& scene);
        void DrawSaveAs(EditorMenuAction action, const Scene& activeScene);

        [[nodiscard]] std::optional<std::filesystem::path> ResolveScenePathFromInput();
        [[nodiscard]] std::unique_ptr<Scene> TryOpen();
        [[nodiscard]] std::unique_ptr<Scene> DrawOpen(EditorMenuAction action);
        void DrawFailure();

        ProjectPaths m_ProjectPaths;
        std::optional<std::filesystem::path> m_ScenePath;
        std::string m_Input;
        std::string m_Error;
        bool m_SceneSavedThisFrame = false;
    };
}
