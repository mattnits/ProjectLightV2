#pragma once

#include <variant>

#include "ProjectLight/Editor/History/DuplicateEntityEdit.h"
#include "ProjectLight/Editor/History/MeshVisibilityEdit.h"
#include "ProjectLight/Editor/History/NameEdit.h"
#include "ProjectLight/Editor/History/TransformEdit.h"

namespace ProjectLight
{
    using EditorEdit =
        std::variant<TransformEdit, NameEdit, MeshVisibilityEdit, DuplicateEntityEdit>;
}
