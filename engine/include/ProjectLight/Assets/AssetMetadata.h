#pragma once

#include <filesystem>
#include <optional>

#include "ProjectLight/Assets/AssetFileType.h"
#include "ProjectLight/Assets/AssetHandle.h"

namespace ProjectLight
{
    class ProjectPaths;

    struct AssetMetadata
    {
        AssetHandle Handle{};
        AssetFileType Type = AssetFileType::Unknown;
        std::filesystem::path SourcePath; // Relative to this project's Assets folder.
    };

    [[nodiscard]] std::optional<AssetMetadata>
    MakeAssetMetadata(const ProjectPaths& paths, AssetHandle handle,
                      const std::filesystem::path& sourcePath);
}
