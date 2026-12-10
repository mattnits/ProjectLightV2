#pragma once

#include "ProjectLight/Assets/AssetHandle.h"

namespace ProjectLight
{
    class Mesh;

    struct MeshRendererComponent
    {
        AssetHandle MeshAsset{};
        const Mesh* MeshResource{};
        bool IsVisible{true};
    };
}
