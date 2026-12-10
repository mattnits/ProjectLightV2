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

        // Returns a replacement scene only when New or Open succeeds.
        [[nodiscard]] std::unique_ptr<Scene>
        OnImGuiRender(EditorMenuAction action, const Scene& activeScene,
                      const std::filesystem::path& currentRelativeDirectory);
        [[nodiscard]] bool WasSceneSavedThisFrame() const noexcept;

    private:
        [[nodiscard]] std::unique_ptr<Scene> DrawNew(EditorMenuAction action);
        [[nodiscard]] bool SaveTo(const Scene& scene, const std::filesystem::path& path);
        void HandleSave(EditorMenuAction& action, const Scene& activeScene);
        [[nodiscard]] bool TrySaveAs(const Scene& scene,
                                     const std::filesystem::path& currentRelativeDirectory);
        void DrawSaveAs(EditorMenuAction action, const Scene& activeScene,
                        const std::filesystem::path& currentRelativeDirectory);

        [[nodiscard]] std::optional<std::filesystem::path>
        ResolveScenePathFromInput(const std::filesystem::path& currentRelativeDirectory);
        [[nodiscard]] std::unique_ptr<Scene>
        TryOpen(const std::filesystem::path& currentRelativeDirectory);
        [[nodiscard]] std::unique_ptr<Scene>
        DrawOpen(EditorMenuAction action, const std::filesystem::path& currentRelativeDirectory);
        void DrawFailure();

        ProjectPaths m_ProjectPaths;
        std::optional<std::filesystem::path> m_ScenePath;
        std::string m_Input;
        std::string m_Error;
        bool m_SceneSavedThisFrame = false;
    };
}
