#pragma once

#include <glm/mat4x4.hpp>

#include "ProjectLight/Renderer/LineRenderer.h"
#include "ProjectLight/Renderer/Shader.h"
#include "ProjectLight/Scene/Entity.h"

namespace ProjectLight
{
    class EntityPickMap;
    class Renderer;
    class Scene;

    class EditorSceneRenderer
    {
    public:
        EditorSceneRenderer();

        void RenderMeshes(const Renderer& renderer, Scene& scene, const glm::mat4& viewProjection,
                          Entity selectedEntity, EntityPickMap& pickMap);
        void FlushSelectionOutline(const Renderer& renderer, const glm::mat4& viewProjection);

    private:
        Shader m_MeshShader;
        LineRenderer m_SelectionLines;
    };
}
