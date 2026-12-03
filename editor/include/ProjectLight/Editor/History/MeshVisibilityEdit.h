#pragma once

#include "ProjectLight/Scene/Entity.h"

namespace ProjectLight
{
    struct MeshVisibilityEdit
    {
        Entity Target;
        bool Before{true};
        bool After{true};
    };
}
