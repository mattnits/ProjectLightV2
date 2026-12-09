#pragma once

#include <filesystem>
#include <memory>
#include <string>

#include "ProjectLight/Scene/Scene.h"

namespace ProjectLight
{
    class SceneSerializer
    {
    public:
        [[nodiscard]] static bool Save(const Scene& scene, const std::filesystem::path& filePath,
                                       std::string& error);
        [[nodiscard]] static std::unique_ptr<Scene> Load(const std::filesystem::path& filePath,
                                                         std::string& error);
    };
}
