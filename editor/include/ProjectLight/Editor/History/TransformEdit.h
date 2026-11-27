#pragma once

#include "ProjectLight/Scene/Components/TransformComponent.h"
#include "ProjectLight/Scene/Entity.h"

namespace ProjectLight
{
    struct TransformEdit
    {
        Entity Target;
        TransformComponent Before;
        TransformComponent After;
    };
}
