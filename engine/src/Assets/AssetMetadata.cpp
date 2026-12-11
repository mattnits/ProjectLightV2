#include "ProjectLight/Assets/AssetMetadata.h"

#include <filesystem>
#include <optional>

#include "ProjectLight/Assets/ProjectPath.h"

namespace ProjectLight
{
    std::optional<AssetMetadata> MakeAssetMetadata(const ProjectPaths& paths, AssetHandle handle,
                                                   const std::filesystem::path& sourcePath) {
        if (!handle.IsValid() || sourcePath.empty() || sourcePath.has_root_path()) {
            return std::nullopt;
        }

        try {
            const auto resolved = paths.ResolveAssetPath(sourcePath);
            if (!resolved || *resolved == paths.GetAssetRoot()) {
                return std::nullopt;
            }
            if (std::filesystem::is_directory(*resolved)) {
                return std::nullopt;
            }

            const auto relativePath = resolved->lexically_relative(paths.GetAssetRoot());
            if (relativePath.empty())
                return std::nullopt;

            return AssetMetadata{handle, ClassifyAssetFile(relativePath), relativePath};
        } catch (const std::filesystem::filesystem_error&) {
            return std::nullopt;
        }
    }
}
