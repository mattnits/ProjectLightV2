#pragma once

#include <string>

#include "ProjectLight/Editor/History/EntityTarget.h"

namespace ProjectLight
{
    struct NameEdit
    {
        EntityTarget Target;
        std::string Before;
        std::string After;
    };
}
