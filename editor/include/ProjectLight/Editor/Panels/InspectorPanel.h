#pragma once

#include <glm/vec3.hpp>
#include <string>

namespace ProjectLight
{
    class Scene;
    class Entity;
    class EditHistory;

    class InspectorPanel
    {
    public:
        InspectorPanel() = default;
        void OnImGuiRender(Scene& scene, Entity entity, EditHistory& history);

    private:
        void DrawTransformControl(const char* label, glm::vec3& value, Scene& scene, Entity entity,
                                  EditHistory& history);
        void DrawNameControl(Scene& scene, Entity entity, EditHistory& history);

        std::string m_ActiveControl;
    };

}
