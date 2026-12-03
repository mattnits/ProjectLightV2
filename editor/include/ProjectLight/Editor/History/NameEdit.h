#pragma once

#include <string>

#include "ProjectLight/Scene/Entity.h"

namespace ProjectLight
{
    struct NameEdit
    {
        Entity Target;
        std::string Before;
        std::string After;
    };
}
