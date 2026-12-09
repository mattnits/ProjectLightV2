#pragma once

#include <cstdint>
#include <filesystem>
#include <system_error>
#include <unordered_map>

#include "ProjectLight/Assets/AssetMetadata.h"

namespace ProjectLight
{
    class ProjectPaths;

    enum class AssetRegistrationResult
    {
        Registered,
        InvalidAsset,
        HandleConflict,
        PathConflict
    };

    struct AssetSourceCheck
    {
        const AssetMetadata* Metadata = nullptr;
        std::error_code Error;
    };

    class AssetRegistry
    {
    public:
        explicit AssetRegistry(const ProjectPaths& paths);

        [[nodiscard]] AssetRegistrationResult Register(AssetHandle handle,
                                                       const std::filesystem::path& sourcePath);
        [[nodiscard]] const AssetMetadata* Find(AssetHandle handle) const;
        [[nodiscard]] AssetSourceCheck CheckSource(AssetHandle handle) const;

    private:
        const ProjectPaths& m_Paths;
        std::unordered_map<std::uint64_t, AssetMetadata> m_ByHandle;
    };
}
