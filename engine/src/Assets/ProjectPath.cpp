#include "ProjectLight/Assets/ProjectPath.h"

#include <stdexcept>

namespace
{
    bool IsWithinRoot(const std::filesystem::path& root, const std::filesystem::path& candidate) {
        auto rootPart = root.begin();
        auto candidatePart = candidate.begin();

        while (rootPart != root.end()) {
            if (candidatePart == candidate.end() || *rootPart != *candidatePart)
                return false;

            ++rootPart;
            ++candidatePart;
        }

        return true;
    }
}

namespace ProjectLight
{
    ProjectPaths::ProjectPaths(const std::filesystem::path& projectRoot,
                               const std::filesystem::path& assetDirectory) {
        namespace fs = std::filesystem;

        if (assetDirectory.empty() || assetDirectory.has_root_path())
            throw std::invalid_argument("Asset directory must be relative to the project root");

        m_ProjectRoot = fs::canonical(projectRoot);
        if (!fs::is_directory(m_ProjectRoot))
            throw std::invalid_argument("Project root must be a directory");

        m_AssetRoot = fs::canonical(m_ProjectRoot / assetDirectory);
        if (!IsWithinRoot(m_ProjectRoot, m_AssetRoot))
            throw std::invalid_argument("Asset directory escapes the project root");

        if (!fs::is_directory(m_AssetRoot))
            throw std::invalid_argument("Asset root must be a directory");
    }

    const std::filesystem::path& ProjectPaths::GetProjectRoot() const noexcept {
        return m_ProjectRoot;
    }

    const std::filesystem::path& ProjectPaths::GetAssetRoot() const noexcept {
        return m_AssetRoot;
    }

    std::optional<std::filesystem::path>
    ProjectPaths::ResolveAssetPath(const std::filesystem::path& relativePath) const {
        if (relativePath.has_root_path())
            return std::nullopt;

        // Resolves existing path components, including symlinks, while allowing a target file that
        // does not exist yet
        const auto resolved = std::filesystem::weakly_canonical(m_AssetRoot / relativePath);
        if (!IsWithinRoot(m_AssetRoot, resolved))
            return std::nullopt;

        return resolved;
    }
}
