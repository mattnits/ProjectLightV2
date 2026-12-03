#include "ProjectLight/Editor/History/EntityTarget.h"

#include "ProjectLight/Scene/Scene.h"

namespace ProjectLight
{
    Entity EntityTarget::Resolve(Scene& scene) const {
        if (Owner != &scene) {
            return {};
        }

        return scene.FindEntityByUUID(ID);
    }
}
