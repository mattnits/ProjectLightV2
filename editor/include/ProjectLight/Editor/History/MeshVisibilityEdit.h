#pragma once

#include "ProjectLight/Editor/History/EntityTarget.h"

namespace ProjectLight
{
    struct MeshVisibilityEdit
    {
        EntityTarget Target;
        bool Before{true};
        bool After{true};
    };
}
