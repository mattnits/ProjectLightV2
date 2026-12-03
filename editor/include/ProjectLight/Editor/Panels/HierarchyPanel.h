#pragma once

namespace ProjectLight
{
    class Scene;
    class Entity;

    class HierarchyPanel
    {
    public:
        [[nodiscard]] bool OnImGuiRender(Scene& scene, Entity& selectedEntity,
                                         Entity& entityToDuplicate);

    private:
        void DrawEntityNode(Scene& scene, Entity entity, Entity& selectedEntity,
                            Entity& entityToDelete, Entity& entityToDuplicate);
    };
}
