#include "ProjectLight/Assets/AssetRegistry.h"

#include <string>
#include <utility>

#include "ProjectLight/Assets/ProjectPath.h"
#include "ProjectLight/Core/Ascii.h"

namespace
{
    std::u8string AssetPathKey(const std::filesystem::path& path) {
        std::u8string key = path.generic_u8string();
        ProjectLight::FoldAsciiInPlace(key);
        return key;
    }
}

namespace ProjectLight
{
    AssetRegistry::AssetRegistry(const ProjectPaths& paths) : m_Paths(paths) {}

    const AssetMetadata* AssetRegistry::Find(AssetHandle handle) const {
        const auto found = m_ByHandle.find(handle.GetValue());
        return found == m_ByHandle.end() ? nullptr : &found->second;
    }

    AssetRegistrationResult AssetRegistry::Register(AssetHandle handle,
                                                    const std::filesystem::path& sourcePath) {

        if (m_ByHandle.contains(handle.GetValue())) {
            return AssetRegistrationResult::HandleConflict;
        }
        auto metadata = MakeAssetMetadata(m_Paths, handle, sourcePath);
        if (!metadata) {
            return AssetRegistrationResult::InvalidAsset;
        }

        const auto candidateKey = AssetPathKey(metadata->SourcePath);
        for (const auto& entry : m_ByHandle) {
            if (AssetPathKey(entry.second.SourcePath) == candidateKey) {
                return AssetRegistrationResult::PathConflict;
            }
        }

        m_ByHandle.emplace(handle.GetValue(), std::move(*metadata));
        return AssetRegistrationResult::Registered;
    }

    AssetSourceCheck AssetRegistry::CheckSource(AssetHandle handle) const {
        namespace fs = std::filesystem;
        AssetSourceCheck result{Find(handle), {}};
        if (!result.Metadata) {
            return result;
        }

        try {
            const auto source = m_Paths.ResolveAssetPath(result.Metadata->SourcePath);
            if (!source) {
                result.Error = std::make_error_code(std::errc::permission_denied);
                return result;
            }

            std::error_code error;
            const auto status = fs::status(*source, error);
            if (error)
                result.Error = error;
            else if (status.type() == fs::file_type::not_found)
                result.Error = std::make_error_code(std::errc::no_such_file_or_directory);
            else if (fs::is_directory(status))
                result.Error = std::make_error_code(std::errc::is_a_directory);
            else if (!fs::is_regular_file(status))
                result.Error = std::make_error_code(std::errc::operation_not_supported);
        } catch (const fs::filesystem_error& error) {
            result.Error = error.code();
        }

        return result;
    }
}
