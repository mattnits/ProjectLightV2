#include "ProjectLight/Editor/Renderer/EditorSceneRenderer.h"

#include <cstdint>
#include <filesystem>
#include <glm/vec3.hpp>

#include "ProjectLight/Assets/AssetHandle.h"
#include "ProjectLight/Editor/Picking/EntityPickMap.h"
#include "ProjectLight/Math/BoundingBox.h"
#include "ProjectLight/Renderer/Mesh.h"
#include "ProjectLight/Renderer/Renderer.h"
#include "ProjectLight/Scene/Scene.h"

namespace ProjectLight
{
    namespace
    {
        const std::filesystem::path MeshVertexShaderPath =
            std::filesystem::path{PROJECTLIGHT_EDITOR_SHADER_DIR} / "Mesh.vert";
        const std::filesystem::path MeshFragmentShaderPath =
            std::filesystem::path{PROJECTLIGHT_EDITOR_SHADER_DIR} / "Mesh.frag";
        const glm::vec3 SelectionColor{1.0F, 0.6F, 0.1F};
    }

    EditorSceneRenderer::EditorSceneRenderer()
        : m_MeshShader(Shader::FromFiles(MeshVertexShaderPath, MeshFragmentShaderPath)) {}

    void EditorSceneRenderer::RenderMeshes(const Renderer& renderer, Scene& scene,
                                           const glm::mat4& viewProjection, Entity selectedEntity,
                                           EntityPickMap& pickMap) {
        m_MeshShader.SetMatrix4("u_ViewProjection", viewProjection);

        scene.ForEachRenderable(
            [&](Entity entity, AssetHandle meshHandle, const glm::mat4& worldMatrix) {
                const Mesh* mesh = renderer.ResolveMesh(meshHandle);
                if (mesh == nullptr) {
                    return;
                }
                const std::uint32_t pickingID = pickMap.Register(entity);
                m_MeshShader.SetUInt("u_PickingID", pickingID);
                m_MeshShader.SetMatrix4("u_Model", worldMatrix);
                renderer.DrawIndexed(m_MeshShader, mesh->GetVertexArray(),
                                     PrimitiveTopology::Triangles);

                if (entity == selectedEntity) {
                    BoundingBox bounds = mesh->GetBounds();
                    const glm::vec3 padding =
                        (bounds.Maximum - bounds.Minimum) * 0.005F + glm::vec3{0.001F};
                    bounds.Minimum -= padding;
                    bounds.Maximum += padding;
                    m_SelectionLines.AddBoundingBox(bounds, worldMatrix, SelectionColor);
                }
            });
    }

    void EditorSceneRenderer::FlushSelectionOutline(const Renderer& renderer,
                                                    const glm::mat4& viewProjection) {
        m_SelectionLines.Flush(renderer, viewProjection);
    }
}
