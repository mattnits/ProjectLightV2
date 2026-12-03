#pragma once

#include <cstdint>
#include <vector>

#include "ProjectLight/Scene/Entity.h"

namespace ProjectLight
{
    class Scene;

    class EntityPickMap
    {
    public:
        static constexpr std::uint32_t NoEntityID = 0;

        void Clear();

        [[nodiscard]] std::uint32_t Register(Entity entity);
        [[nodiscard]] Entity Resolve(const Scene& scene, std::uint32_t pickingID) const;

    private:
        std::vector<Entity> m_Entities;
    };
}
