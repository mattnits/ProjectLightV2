#pragma once

#include <glm/vec3.hpp>
#include <string>

namespace ProjectLight
{
    class Scene;
    class Entity;
    class TransformHistory;

    class InspectorPanel
    {
    public:
        InspectorPanel() = default;
        void OnImGuiRender(Scene& scene, Entity entity, TransformHistory& history);

    private:
        void DrawTransformControl(const char* label, glm::vec3& value, Scene& scene, Entity entity,
                                  TransformHistory& history);

        std::string m_ActiveControl;
    };

}
