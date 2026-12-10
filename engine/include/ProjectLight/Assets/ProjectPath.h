#pragma once

#include <filesystem>
#include <optional>

namespace ProjectLight
{
    class ProjectPaths
    {
    public:
        ProjectPaths(const std::filesystem::path& projectRoot,
                     const std::filesystem::path& assetDirectory);

        [[nodiscard]] const std::filesystem::path& GetProjectRoot() const noexcept;
        [[nodiscard]] const std::filesystem::path& GetAssetRoot() const noexcept;
        [[nodiscard]] std::optional<std::filesystem::path>
        ResolveAssetPath(const std::filesystem::path& relativePath) const;

    private:
        std::filesystem::path m_ProjectRoot;
        std::filesystem::path m_AssetRoot;
    };
}
