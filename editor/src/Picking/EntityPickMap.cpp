#include "ProjectLight/Editor/Picking/EntityPickMap.h"

#include <cstddef>
#include <limits>
#include <stdexcept>

#include "ProjectLight/Scene/Scene.h"

namespace ProjectLight
{

    void EntityPickMap::Clear() {
        m_Entities.clear();
    }

    std::uint32_t EntityPickMap::Register(Entity entity) {
        if (!entity.IsValid()) {
            return NoEntityID;
        }
        if (m_Entities.size() >= std::numeric_limits<std::uint32_t>::max()) {
            throw std::overflow_error("Picking ID limit reached");
        }

        m_Entities.push_back(entity);
        return static_cast<std::uint32_t>(m_Entities.size());
    }

    Entity EntityPickMap::Resolve(const Scene& scene, std::uint32_t pickingID) const {
        if (pickingID == NoEntityID || pickingID > m_Entities.size()) {
            return {};
        }

        const std::size_t index = static_cast<std::size_t>(pickingID - 1);
        const Entity entity = m_Entities[index];
        if (!scene.IsValid(entity)) {
            return {};
        }

        return entity;
    }
}
