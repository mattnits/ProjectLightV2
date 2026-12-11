#pragma once

#include <filesystem>
#include <system_error>

namespace ProjectLight
{
    class ProjectPaths;

    [[nodiscard]] std::error_code CreateAssetDirectory(const ProjectPaths& paths,
                                                       const std::filesystem::path& relativeParent,
                                                       const std::filesystem::path& directoryName);
    [[nodiscard]] std::error_code RenameAssetEntry(const ProjectPaths& paths,
                                                   const std::filesystem::path& sourceRelativePath,
                                                   const std::filesystem::path& newName);
    [[nodiscard]] std::error_code
    MoveAssetEntry(const ProjectPaths& paths, const std::filesystem::path& sourceRelativePath,
                   const std::filesystem::path& destinationRelativeDirectory);
    [[nodiscard]] std::error_code DeleteAssetEntry(const ProjectPaths& paths,
                                                   const std::filesystem::path& sourceRelativePath);
    [[nodiscard]] std::error_code
    DuplicateSceneFile(const ProjectPaths& paths, const std::filesystem::path& sourceRelativePath,
                       const std::filesystem::path& duplicateFileName);
}
