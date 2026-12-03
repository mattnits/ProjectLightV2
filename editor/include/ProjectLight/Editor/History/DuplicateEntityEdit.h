#pragma once

#include <optional>
#include <string>

#include "ProjectLight/Editor/History/EntityTarget.h"
#include "ProjectLight/Scene/Components/MeshRendererComponent.h"
#include "ProjectLight/Scene/Components/TransformComponent.h"

namespace ProjectLight
{
    struct DuplicateEntityEdit
    {
        EntityTarget Target;
        std::string Name;
        TransformComponent Transform;
        std::optional<MeshRendererComponent> MeshRenderer;
    };
}
