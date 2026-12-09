#pragma once

#include <filesystem>

namespace ProjectLight
{
    enum class AssetFileType
    {
        Unknown,
        Image,
        Model,
        Shader
    };

    [[nodiscard]] AssetFileType ClassifyAssetFile(const std::filesystem::path& path);
}
