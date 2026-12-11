#pragma once

#include <cstdint>
#include <memory>
#include <unordered_map>

#include "ProjectLight/Assets/AssetHandle.h"

namespace ProjectLight
{
    class Mesh;

    class MeshResourceCache
    {
    public:
        MeshResourceCache();
        ~MeshResourceCache();

        MeshResourceCache(const MeshResourceCache&) = delete;
        MeshResourceCache& operator=(const MeshResourceCache&) = delete;

        [[nodiscard]] const Mesh* Resolve(AssetHandle handle);

    private:
        std::unordered_map<std::uint64_t, std::unique_ptr<Mesh>> m_Meshes;
    };
}
