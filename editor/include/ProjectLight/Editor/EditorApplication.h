#pragma once

#include <filesystem>
#include <memory>
#include <optional>
#include <string>

#include "ProjectLight/Assets/ProjectPath.h"
#include "ProjectLight/Core/Application.h"
#include "ProjectLight/Core/Timestep.h"
#include "ProjectLight/Editor/Camera/EditorCamera.h"
#include "ProjectLight/Editor/History/EditHistory.h"
#include "ProjectLight/Editor/Panels/ContentBrowserPanel.h"
#include "ProjectLight/Editor/Panels/HierarchyPanel.h"
#include "ProjectLight/Editor/Panels/InspectorPanel.h"
#include "ProjectLight/Editor/Panels/PerformancePanel.h"
#include "ProjectLight/Editor/Panels/ViewportPanel.h"
#include "ProjectLight/Editor/Picking/EntityPickMap.h"
#include "ProjectLight/Editor/Renderer/GridRenderer.h"
#include "ProjectLight/Renderer/DebugLineRenderer.h"
#include "ProjectLight/Renderer/Mesh.h"
#include "ProjectLight/Renderer/Shader.h"
#include "ProjectLight/Scene/Scene.h"

namespace ProjectLight
{
    class Engine;
    class Input;

    class EditorApplication : public Application
    {
    public:
        explicit EditorApplication(Engine& engine, ProjectPaths projectPaths);

        void OnStart() override;
        void OnUpdate(Timestep timestep) override;
        void OnRender() override;
        void OnShutdown() override;

    private:
        void UpdateCapturedCameraControls(Timestep timestep, const Input& input);
        void LoadEditorCameraState();
        void SaveEditorCameraState() const;
        void SetDefaultContainerDocks();
        void HandleHistoryShortcuts();
        void HandleFocusShortcut();
        void DuplicateEntity(Entity source);
        void HandleViewportSelection();
        void ReplaceActiveScene(std::unique_ptr<Scene> replacement,
                                std::optional<std::filesystem::path> path);
        [[nodiscard]] bool SaveSceneTo(const std::filesystem::path& path, std::string& error);
        [[nodiscard]] bool TrySaveSceneAs();

        struct SceneFileDialogState
        {
            std::string Input;
            std::string Error;
        };

        Engine& m_Engine;
        ProjectPaths m_ProjectPaths;
        Shader m_MeshShader;
        Mesh m_CubeMesh;
        std::unique_ptr<Scene> m_ActiveScene;
        std::optional<std::filesystem::path> m_ScenePath;
        Entity m_SelectedEntity;
        EntityPickMap m_EntityPickMap;
        EditHistory m_EditHistory;

        InspectorPanel m_Inspector;
        ViewportPanel m_Viewport;
        PerformancePanel m_PerformancePanel;
        HierarchyPanel m_Hierarchy;
        ContentBrowserPanel m_ContentBrowser;

        Timestep m_LastTimestep;
        EditorCamera m_EditorCamera;
        GridRenderer m_GridRenderer;
        DebugLineRenderer m_DebugLineRenderer;

        SceneFileDialogState m_SceneFileDialog;
    };
}
