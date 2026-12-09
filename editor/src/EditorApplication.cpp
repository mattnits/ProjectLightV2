#include "ProjectLight/Editor/EditorApplication.h"

#include <GLFW/glfw3.h>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <format>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <misc/cpp/imgui_stdlib.h>
#include <optional>
#include <string>
#include <system_error>
#include <utility>

#include "ProjectLight/Core/Engine.h"
#include "ProjectLight/Core/Log.h"
#include "ProjectLight/Editor/Camera/EditorCameraPersistence.h"
#include "ProjectLight/Editor/Picking/ViewportCoords.h"
#include "ProjectLight/Editor/UI/EditorMenuBar.h"
#include "ProjectLight/Input/Input.h"
#include "ProjectLight/Math/BoundingBox.h"
#include "ProjectLight/Math/Ray.h"
#include "ProjectLight/Renderer/PrimitiveGeometry.h"
#include "ProjectLight/Renderer/Renderer.h"
#include "ProjectLight/Scene/Components/MeshRendererComponent.h"
#include "ProjectLight/Scene/SceneSerializer.h"

#ifdef IMGUI_HAS_DOCK
#include <imgui_internal.h>
#endif

namespace ProjectLight
{
    namespace
    {
        const std::filesystem::path EditorCameraStatePath{"editor_camera.ini"};

        const std::filesystem::path MeshVertexShaderPath =
            std::filesystem::path{PROJECTLIGHT_EDITOR_SHADER_DIR} / "Mesh.vert";

        const std::filesystem::path MeshFragmentShaderPath =
            std::filesystem::path{PROJECTLIGHT_EDITOR_SHADER_DIR} / "Mesh.frag";

        const glm::vec3 SelectionColor{1.0F, 0.6F, 0.1F};
    }

    EditorApplication::EditorApplication(Engine& engine, ProjectPaths projectPaths)
        : m_Engine(engine), m_ProjectPaths(std::move(projectPaths)),
          m_MeshShader(Shader::FromFiles(MeshVertexShaderPath, MeshFragmentShaderPath)),
          m_CubeMesh(PrimitiveGeometry::CreateCube(3)), m_ActiveScene(std::make_unique<Scene>()),
          m_ContentBrowser(m_ProjectPaths) {
        m_SelectedEntity = m_ActiveScene->CreateEntity("Cube");

        static_cast<void>(m_ActiveScene->AddComponent<MeshRendererComponent>(
            m_SelectedEntity, MeshRendererComponent{
                                  .MeshResource = &m_CubeMesh,
                              }));
        m_ActiveScene->CreateEntity("No Mesh Entity");
    }

    void EditorApplication::OnStart() {
        IMGUI_CHECKVERSION();

        ImGui::CreateContext();

        ImGuiIO& io = ImGui::GetIO();

        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

#ifdef IMGUI_HAS_DOCK
        io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
#endif

        ImGui::StyleColorsDark();

        auto* window = static_cast<GLFWwindow*>(m_Engine.GetWindow().GetNativeHandle());

        ImGui_ImplGlfw_InitForOpenGL(window, true);
        ImGui_ImplOpenGL3_Init("#version 460");

        LoadEditorCameraState();
    }

    void EditorApplication::OnUpdate(Timestep timestep) {
        m_LastTimestep = timestep;
        const glm::ivec2 viewportSize = m_Viewport.GetContentSize();

        if (!m_EditorCamera.SetViewportSize(viewportSize.x, viewportSize.y)) {
            Log::Warn("Editor camera rejected viewport size {}x{}", viewportSize.x, viewportSize.y);
        }

        const Input& input = m_Engine.GetInput();
        Window& window = m_Engine.GetWindow();

        const bool isViewportHovered = m_Viewport.IsHovered();
        const bool isAltDown =
            input.IsKeyDown(KeyCode::LeftAlt) || input.IsKeyDown(KeyCode::RightAlt);

        const bool isOrbiting =
            isViewportHovered && isAltDown && input.IsMouseButtonDown(MouseButton::Left);

        if (isViewportHovered && input.WasMouseButtonPressed(MouseButton::Right)) {
            window.SetCursorMode(CursorMode::Captured);
        }

        if (window.GetCursorMode() == CursorMode::Captured &&
            input.WasMouseButtonReleased(MouseButton::Right)) {
            window.SetCursorMode(CursorMode::Normal);
        }

        // Navigation priority: captured fly mode, then orbit, then pan
        // Mouse wheel may combine with orbit or pan
        if (window.GetCursorMode() == CursorMode::Captured) {
            UpdateCapturedCameraControls(timestep, input);
        } else if (isOrbiting) {
            m_EditorCamera.Orbit(input.GetMouseDelta());
        } else if (isViewportHovered && input.IsMouseButtonDown(MouseButton::Middle)) {
            m_EditorCamera.Pan(input.GetMouseDelta());
        }

        const double scrollDelta = input.GetScrollDelta().y;
        if (window.GetCursorMode() != CursorMode::Captured && isViewportHovered &&
            scrollDelta != 0.0) {
            const glm::vec2 mousePosition =
                m_Viewport.GetNormalizedMousePosition().value_or(glm::vec2{0.5F, 0.5F});
            const Ray mouseRay = m_EditorCamera.GetCamera().CreateViewportRay(mousePosition);
            m_EditorCamera.Dolly(scrollDelta, mouseRay.Direction);
        }
    }

    void EditorApplication::OnRender() {
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        EditorMenuAction menuAction = DrawEditorMenuBar();
        SetDefaultContainerDocks();

        if (menuAction == EditorMenuAction::SaveScene) {
            if (m_ScenePath) {
                const std::filesystem::path path = *m_ScenePath;
                if (!SaveSceneTo(path, m_SceneFileDialog.Error)) {
                    ImGui::OpenPopup("Save Failed");
                }
            } else {
                menuAction = EditorMenuAction::SaveSceneAs;
            }
        }

        if (menuAction == EditorMenuAction::NewScene) {
            ImGui::OpenPopup("Create New Scene");
        }

        if (ImGui::BeginPopupModal("Create New Scene", nullptr,
                                   ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextUnformatted("Discard the current scene and create a new one?");

            if (ImGui::Button("Create")) {
                ReplaceActiveScene(std::make_unique<Scene>(), std::nullopt);
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) {
                ImGui::CloseCurrentPopup();
            }

            ImGui::EndPopup();
        }

        if (menuAction == EditorMenuAction::OpenScene) {
            m_SceneFileDialog.Input.clear();
            m_SceneFileDialog.Error.clear();
            ImGui::OpenPopup("Open Scene");
        }

        if (ImGui::BeginPopupModal("Open Scene", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            const std::filesystem::path folder =
                m_ProjectPaths.GetAssetRoot() / m_ContentBrowser.GetCurrentRelativeDirectory();
            ImGui::TextWrapped("Folder: %s", folder.string().c_str());
            ImGui::TextWrapped("Opening replaces the current scene and discards unsaved edits.");

            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted("name:");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(220.0F);
            ImGui::InputText("##OpenSceneName", &m_SceneFileDialog.Input);
            ImGui::TextDisabled(".plscene will be added if omitted");

            ImGui::BeginDisabled();
            ImGui::Button("Open");
            ImGui::EndDisabled();
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) {
                ImGui::CloseCurrentPopup();
            }

            ImGui::EndPopup();
        }

        if (menuAction == EditorMenuAction::SaveSceneAs) {
            m_SceneFileDialog.Input = m_ScenePath ? m_ScenePath->stem().string() : "Untitled";
            m_SceneFileDialog.Error.clear();
            ImGui::OpenPopup("Save Scene As");
        }

        if (ImGui::BeginPopupModal("Save Scene As", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            const std::filesystem::path folder =
                m_ProjectPaths.GetAssetRoot() / m_ContentBrowser.GetCurrentRelativeDirectory();
            ImGui::TextWrapped("Folder: %s", folder.string().c_str());

            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted("name:");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(220.0F);
            ImGui::InputText("##SceneName", &m_SceneFileDialog.Input);
            ImGui::TextDisabled(".plscene will be added");

            if (!m_SceneFileDialog.Error.empty()) {
                ImGui::TextWrapped("%s", m_SceneFileDialog.Error.c_str());
            }

            if (ImGui::Button("Save") && TrySaveSceneAs()) {
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) {
                ImGui::CloseCurrentPopup();
            }

            ImGui::EndPopup();
        }

        if (ImGui::BeginPopupModal("Save Failed", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextWrapped("%s", m_SceneFileDialog.Error.c_str());

            if (ImGui::Button("OK")) {
                ImGui::CloseCurrentPopup();
            }

            ImGui::EndPopup();
        }

        const Entity previousSelection = m_SelectedEntity;
        Entity entityToDuplicate;
        if (m_Hierarchy.OnImGuiRender(*m_ActiveScene, m_SelectedEntity, entityToDuplicate)) {
            m_EditHistory.Clear();
        }

        if (m_ActiveScene->IsValid(entityToDuplicate)) {
            DuplicateEntity(entityToDuplicate);
        }

        if (!m_ActiveScene->IsValid(m_SelectedEntity)) {
            m_SelectedEntity = {};
        }

        if (previousSelection != m_SelectedEntity && m_EditHistory.HasActiveEdit()) {
            if (!m_EditHistory.CommitEdit(*m_ActiveScene)) {
                m_EditHistory.Clear();
            }
        }

        m_Inspector.OnImGuiRender(*m_ActiveScene, m_SelectedEntity, m_EditHistory);
        m_ContentBrowser.OnImGuiRender();

        HandleHistoryShortcuts();
        if (!m_ActiveScene->IsValid(m_SelectedEntity)) {
            m_SelectedEntity = {};
        }
        m_Viewport.OnImGuiRender(m_EditorCamera.GetCamera().GetOrientation());
        HandleFocusShortcut();

        m_Viewport.BeginRender();

        const Camera& camera = m_EditorCamera.GetCamera();

        const glm::mat4 viewProjectionMatrix =
            camera.GetProjectionMatrix() * camera.GetViewMatrix();
        const Renderer& renderer = m_Engine.GetRenderer();
        const float gridScaleDistance =
            std::max(std::abs(camera.GetPosition().y), m_EditorCamera.GetPivotDistance());

        m_GridRenderer.Render(m_Engine.GetRenderer(), viewProjectionMatrix,
                              m_EditorCamera.GetPivot(), gridScaleDistance);

        m_EntityPickMap.Clear();
        m_Viewport.SetPickingOutputEnabled(true);
        m_MeshShader.SetMatrix4("u_ViewProjection", viewProjectionMatrix);

        m_ActiveScene->ForEachRenderable([&](Entity entity, const Mesh& mesh,
                                             const glm::mat4& worldMatrix) {
            const std::uint32_t pickingID = m_EntityPickMap.Register(entity);
            m_MeshShader.SetUInt("u_PickingID", pickingID);
            m_MeshShader.SetMatrix4("u_Model", worldMatrix);

            renderer.DrawIndexed(m_MeshShader, mesh.GetVertexArray(), PrimitiveTopology::Triangles);

            if (entity == m_SelectedEntity) {
                BoundingBox bounds = mesh.GetBounds();
                const glm::vec3 padding =
                    (bounds.Maximum - bounds.Minimum) * 0.005F + glm::vec3{0.001F};

                bounds.Minimum -= padding;
                bounds.Maximum += padding;

                m_DebugLineRenderer.AddBoundingBox(bounds, worldMatrix, SelectionColor);
            }
        });

        m_Viewport.SetPickingOutputEnabled(false);
        m_DebugLineRenderer.Flush(m_Engine.GetRenderer(), viewProjectionMatrix);

        m_Viewport.EndRender();

        HandleViewportSelection();
        m_PerformancePanel.OnImGuiRender(renderer.GetStatistics(),
                                         renderer.GetPerformanceMeasurements(), m_LastTimestep);

        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    }

    void EditorApplication::OnShutdown() {
        SaveEditorCameraState();
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplGlfw_Shutdown();

        ImGui::DestroyContext();
    }

    void EditorApplication::UpdateCapturedCameraControls(Timestep timestep, const Input& input) {
        m_EditorCamera.Rotate(input.GetMouseDelta());

        glm::vec3 movementInput{0.0F};

        if (input.IsKeyDown(KeyCode::W)) {
            movementInput.z += 1.0F;
        }
        if (input.IsKeyDown(KeyCode::S)) {
            movementInput.z -= 1.0F;
        }
        if (input.IsKeyDown(KeyCode::E)) {
            movementInput.y += 1.0F;
        }
        if (input.IsKeyDown(KeyCode::Q)) {
            movementInput.y -= 1.0F;
        }
        if (input.IsKeyDown(KeyCode::D)) {
            movementInput.x += 1.0F;
        }
        if (input.IsKeyDown(KeyCode::A)) {
            movementInput.x -= 1.0F;
        }

        m_EditorCamera.AdjustMovementSpeed(input.GetScrollDelta().y);
        m_EditorCamera.Move(movementInput, timestep);
    }

    void EditorApplication::LoadEditorCameraState() {
        std::error_code fileError;
        const bool stateFileExists = std::filesystem::exists(EditorCameraStatePath, fileError);

        if (fileError) {
            Log::Warn("Could not inspect editor camera state file '{}'",
                      EditorCameraStatePath.string());
            return;
        }
        if (!stateFileExists) {
            return;
        }

        const std::optional<EditorCameraState> state =
            EditorCameraPersistence::Load(EditorCameraStatePath);

        if (!state.has_value()) {
            Log::Warn("Could not parse editor camera state file '{}'",
                      EditorCameraStatePath.string());
            return;
        }
        if (!m_EditorCamera.SetState(*state)) {
            Log::Warn("Editor camera state file '{}' contains invalid values",
                      EditorCameraStatePath.string());
            return;
        }

        Log::Debug("Restored editor camera state");
    }

    void EditorApplication::SaveEditorCameraState() const {
        if (!EditorCameraPersistence::Save(m_EditorCamera.GetState(), EditorCameraStatePath)) {
            Log::Warn("Could not save editor camera state file '{}'",
                      EditorCameraStatePath.string());
            return;
        }

        Log::Debug("Saved editor camera state");
    }

    void EditorApplication::SetDefaultContainerDocks() {
#ifdef IMGUI_HAS_DOCK
        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        const std::string hostName = std::format("WindowOverViewport_{:08X}", viewport->ID);
        const ImGuiID hostID = ImHashStr(hostName.c_str());
        const ImGuiID dockspaceID = ImHashStr("DockSpace", 0, hostID);

        if (ImGui::DockBuilderGetNode(dockspaceID) == nullptr) {
            constexpr float LeftColumnRatio = 0.18F;
            constexpr float RightColumnRatio = 0.20F;
            constexpr float PerformanceHeightRatio = 0.18F;
            constexpr float ContentBrowserHeightRatio = 0.25F;

            ImGui::DockBuilderAddNode(dockspaceID, ImGuiDockNodeFlags_DockSpace);
            ImGui::DockBuilderSetNodeSize(dockspaceID, viewport->WorkSize);

            ImGuiID centerID = dockspaceID;
            ImGuiID rightID = 0;
            ImGuiID leftID = 0;
            ImGuiID performanceID = 0;
            ImGuiID contentBrowserID = 0;

            ImGui::DockBuilderSplitNode(centerID, ImGuiDir_Down, ContentBrowserHeightRatio,
                                        &contentBrowserID, &centerID);
            ImGui::DockBuilderSplitNode(centerID, ImGuiDir_Right, RightColumnRatio, &rightID,
                                        &centerID);
            ImGui::DockBuilderSplitNode(centerID, ImGuiDir_Left,
                                        LeftColumnRatio / (1.0F - RightColumnRatio), &leftID,
                                        &centerID);
            ImGui::DockBuilderSplitNode(leftID, ImGuiDir_Up, PerformanceHeightRatio, &performanceID,
                                        &leftID);

            ImGui::DockBuilderDockWindow("Content Browser", contentBrowserID);
            ImGui::DockBuilderDockWindow("Performance", performanceID);
            ImGui::DockBuilderDockWindow("Hierarchy", leftID);
            ImGui::DockBuilderDockWindow("Viewport", centerID);
            ImGui::DockBuilderDockWindow("Inspector", rightID);

            ImGui::DockBuilderFinish(dockspaceID);
        }

        ImGui::DockSpaceOverViewport(dockspaceID, viewport);
#endif
    }

    void EditorApplication::HandleHistoryShortcuts() {
        const bool undoRequested =
            ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_Z, ImGuiInputFlags_RouteGlobal);
        const bool redoRequested =
            ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_Y, ImGuiInputFlags_RouteGlobal);
        const bool alternateRedoRequested = ImGui::Shortcut(
            ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_Z, ImGuiInputFlags_RouteGlobal);
        const bool duplicateRequested =
            ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_D, ImGuiInputFlags_RouteGlobal);

        if (m_EditHistory.HasActiveEdit() || ImGui::IsAnyItemActive() ||
            ImGui::GetIO().WantTextInput) {
            return;
        }
        if (undoRequested && m_EditHistory.CanUndo()) {
            if (!m_EditHistory.Undo(*m_ActiveScene)) {
                Log::Warn("Could not undo edit");
            }
        } else if ((redoRequested || alternateRedoRequested) && m_EditHistory.CanRedo()) {
            if (!m_EditHistory.Redo(*m_ActiveScene)) {
                Log::Warn("Could not redo edit");
            }
        } else if (duplicateRequested && m_ActiveScene->IsValid(m_SelectedEntity)) {
            DuplicateEntity(m_SelectedEntity);
        }
    }

    void EditorApplication::HandleFocusShortcut() {
        const bool requested = ImGui::Shortcut(ImGuiKey_F, ImGuiInputFlags_RouteGlobal);
        if (!requested || m_Engine.GetWindow().GetCursorMode() == CursorMode::Captured ||
            ImGui::IsAnyItemActive() || ImGui::GetIO().WantTextInput ||
            !m_ActiveScene->IsValid(m_SelectedEntity)) {
            return;
        }

        const glm::mat4 world = m_ActiveScene->GetWorldTransformMatrix(m_SelectedEntity);
        glm::vec3 target = glm::vec3(world[3]);

        if (m_ActiveScene->HasComponent<MeshRendererComponent>(m_SelectedEntity)) {
            const auto& renderer =
                m_ActiveScene->GetComponent<MeshRendererComponent>(m_SelectedEntity);
            if (renderer.MeshResource != nullptr) {
                const BoundingBox& bounds = renderer.MeshResource->GetBounds();
                const glm::vec3 localCenter = (bounds.Minimum + bounds.Maximum) * 0.5F;
                target = glm::vec3(world * glm::vec4(localCenter, 1.0F));
            }
        }
        if (!m_EditorCamera.Focus(target)) {
            Log::Warn("Editor camera could not focus target ({}, {}, {})", target.x, target.y,
                      target.z);
        }
    }

    void EditorApplication::DuplicateEntity(Entity source) {
        if (!m_ActiveScene->IsValid(source)) {
            return;
        }
        if (m_EditHistory.HasActiveEdit() && !m_EditHistory.CommitEdit(*m_ActiveScene)) {
            return;
        }
        const Entity copy = m_EditHistory.DuplicateEntity(*m_ActiveScene, source);
        if (m_ActiveScene->IsValid(copy)) {
            m_SelectedEntity = copy;
        }
    }

    void EditorApplication::HandleViewportSelection() {
        if (!m_Viewport.IsHovered() || !ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            return;
        }
        if (ImGui::GetIO().KeyAlt || ImGui::IsMouseDown(ImGuiMouseButton_Right) ||
            ImGui::IsMouseDown(ImGuiMouseButton_Middle) ||
            m_Engine.GetWindow().GetCursorMode() == CursorMode::Captured) {
            return;
        }

        const auto normalizedPosition = m_Viewport.GetNormalizedMousePosition();
        if (!normalizedPosition) {
            return;
        }

        const auto pixel =
            ViewportToFramebufferPixel(*normalizedPosition, m_Viewport.GetContentSize());
        if (!pixel) {
            return;
        }

        const std::uint32_t pickingID = m_Viewport.ReadPickingID(pixel->x, pixel->y);
        const Entity pickedEntity = m_EntityPickMap.Resolve(*m_ActiveScene, pickingID);
        if (pickedEntity == m_SelectedEntity) {
            return;
        }

        if (m_EditHistory.HasActiveEdit()) {
            if (!m_EditHistory.CommitEdit(*m_ActiveScene)) {
                m_EditHistory.Clear();
            }
        }

        m_SelectedEntity = pickedEntity;
    }

    void EditorApplication::ReplaceActiveScene(std::unique_ptr<Scene> replacement,
                                               std::optional<std::filesystem::path> path) {
        if (!replacement) {
            return;
        }

        m_EditHistory.Clear();
        m_EntityPickMap.Clear();
        m_SelectedEntity = {};
        m_ActiveScene = std::move(replacement);
        m_ScenePath = std::move(path);
    }

    bool EditorApplication::SaveSceneTo(const std::filesystem::path& path, std::string& error) {
        if (!SceneSerializer::Save(*m_ActiveScene, path, error)) {
            return false;
        }

        m_ScenePath = path;
        return true;
    }

    bool EditorApplication::TrySaveSceneAs() {
        namespace fs = std::filesystem;
        m_SceneFileDialog.Error.clear();

        const fs::path name{m_SceneFileDialog.Input};
        if (name.empty() || name == "." || name == ".." || name.has_root_path() ||
            name.has_parent_path()) {
            m_SceneFileDialog.Error = "Enter a file name without folders.";
            return false;
        }

        fs::path fileName = name;
        if (fileName.extension() != ".plscene") {
            fileName += ".plscene";
        }

        try {
            const auto path = m_ProjectPaths.ResolveAssetPath(
                m_ContentBrowser.GetCurrentRelativeDirectory() / fileName);
            if (!path) {
                m_SceneFileDialog.Error = "Scene path must stay inside the Assets folder.";
                return false;
            }

            std::error_code fileError;
            const bool exists = fs::exists(*path, fileError);
            if (fileError) {
                m_SceneFileDialog.Error = "Could not inspect scene file: " + fileError.message();
                return false;
            }
            if (exists && (!m_ScenePath || *path != *m_ScenePath)) {
                m_SceneFileDialog.Error = "A scene with this name already exists.";
                return false;
            }

            return SaveSceneTo(*path, m_SceneFileDialog.Error);
        } catch (const fs::filesystem_error& exception) {
            m_SceneFileDialog.Error = exception.what();
            return false;
        }
    }
}
