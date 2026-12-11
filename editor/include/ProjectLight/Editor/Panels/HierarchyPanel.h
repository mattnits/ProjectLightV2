#pragma once

namespace ProjectLight
{
    class Scene;
    class Entity;

    enum class HierarchyCreateKind
    {
        None,
        EmptyEntity,
        Cube,
        Plane,
        Cone,
        Sphere
    };

    class HierarchyPanel
    {
    public:
        [[nodiscard]] bool OnImGuiRender(Scene& scene, Entity& selectedEntity,
                                         Entity& entityToDuplicate,
                                         HierarchyCreateKind& createKind);

    private:
        void DrawEntityNode(Scene& scene, Entity entity, Entity& selectedEntity,
                            Entity& entityToDelete, Entity& entityToDuplicate);
    };
}
