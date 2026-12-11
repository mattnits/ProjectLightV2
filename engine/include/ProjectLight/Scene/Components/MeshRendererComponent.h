#pragma once

#include "ProjectLight/Assets/AssetHandle.h"

namespace ProjectLight
{
    struct MeshRendererComponent
    {
        AssetHandle MeshAsset{};
        bool IsVisible{true};
    };
}
