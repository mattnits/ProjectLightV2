#pragma once

#include "ProjectLight/Editor/History/EntityTarget.h"
#include "ProjectLight/Scene/Components/TransformComponent.h"

namespace ProjectLight
{
    struct TransformEdit
    {
        EntityTarget Target;
        TransformComponent Before;
        TransformComponent After;
    };
}
