#pragma once

#include "ProjectLight/Core/UUID.h"
#include "ProjectLight/Scene/Entity.h"

namespace ProjectLight
{
    class Scene;

    struct EntityTarget
    {
        const Scene* Owner{};
        UUID ID{0};

        [[nodiscard]] Entity Resolve(Scene& scene) const;
    };
}
