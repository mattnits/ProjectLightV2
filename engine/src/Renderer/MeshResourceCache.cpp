#include "ProjectLight/Renderer/MeshResourceCache.h"

#include <utility>

#include "ProjectLight/Assets/DefaultMeshAssets.h"
#include "ProjectLight/Renderer/Mesh.h"
#include "ProjectLight/Renderer/PrimitiveGeometry.h"

namespace ProjectLight
{
    namespace
    {
        std::unique_ptr<Mesh> CreateBuiltInMesh(AssetHandle handle) {
            if (handle == DefaultMeshAssets::Cube) {
                return std::make_unique<Mesh>(PrimitiveGeometry::CreateCube());
            }
            if (handle == DefaultMeshAssets::Plane) {
                return std::make_unique<Mesh>(PrimitiveGeometry::CreatePlane());
            }
            if (handle == DefaultMeshAssets::Cone) {
                return std::make_unique<Mesh>(PrimitiveGeometry::CreateCone());
            }
            if (handle == DefaultMeshAssets::Sphere) {
                return std::make_unique<Mesh>(PrimitiveGeometry::CreateSphere());
            }
            return nullptr;
        }
    }

    MeshResourceCache::MeshResourceCache() = default;
    MeshResourceCache::~MeshResourceCache() = default;

    const Mesh* MeshResourceCache::Resolve(AssetHandle handle) {
        if (!handle.IsValid()) {
            return nullptr;
        }

        const auto found = m_Meshes.find(handle.GetValue());
        if (found != m_Meshes.end()) {
            return found->second.get();
        }

        std::unique_ptr<Mesh> mesh = CreateBuiltInMesh(handle);
        if (!mesh) {
            return nullptr;
        }

        const Mesh* result = mesh.get();
        m_Meshes.emplace(handle.GetValue(), std::move(mesh));
        return result;
    }
}
