#include "ProjectLight/Editor/Assets/AssetFileOperations.h"

#include <filesystem>
#include <system_error>

#include "ProjectLight/Assets/ProjectPath.h"
#include "ProjectLight/Editor/Assets/EditorScenePaths.h"

namespace ProjectLight
{

    std::error_code CreateAssetDirectory(const ProjectPaths& paths,
                                         const std::filesystem::path& relativeParent,
                                         const std::filesystem::path& directoryName) {
        namespace fs = std::filesystem;

        if (directoryName.empty() || directoryName == "." || directoryName == ".." ||
            directoryName.has_root_path() || directoryName.has_parent_path()) {
            return std::make_error_code(std::errc::invalid_argument);
        }

        try {
            const auto parent = paths.ResolveAssetPath(relativeParent);
            if (!parent)
                return std::make_error_code(std::errc::permission_denied);

            std::error_code error;
            if (!fs::is_directory(*parent, error))
                return error ? error : std::make_error_code(std::errc::not_a_directory);

            const bool created = fs::create_directory(*parent / directoryName, error);
            if (error)
                return error;
            if (!created)
                return std::make_error_code(std::errc::file_exists);

            return {};
        } catch (const fs::filesystem_error& error) {
            return error.code();
        }
    }

    std::error_code RenameAssetEntry(const ProjectPaths& paths,
                                     const std::filesystem::path& sourceRelativePath,
                                     const std::filesystem::path& newName) {
        namespace fs = std::filesystem;

        if (sourceRelativePath.empty() || sourceRelativePath.filename().empty() ||
            sourceRelativePath.filename() == "." || sourceRelativePath.filename() == ".." ||
            newName.empty() || newName == "." || newName == ".." || newName.has_root_path() ||
            newName.has_parent_path()) {
            return std::make_error_code(std::errc::invalid_argument);
        }

        try {
            const auto source = paths.ResolveAssetPath(sourceRelativePath);
            if (!source)
                return std::make_error_code(std::errc::permission_denied);
            if (*source == paths.GetAssetRoot())
                return std::make_error_code(std::errc::invalid_argument);

            std::error_code error;
            const auto sourceStatus =
                fs::symlink_status(paths.GetAssetRoot() / sourceRelativePath, error);
            if (error)
                return error;
            if (sourceStatus.type() == fs::file_type::not_found)
                return std::make_error_code(std::errc::no_such_file_or_directory);
            if (fs::is_symlink(sourceStatus))
                return std::make_error_code(std::errc::operation_not_supported);

            const fs::path destination = source->parent_path() / newName;
            if (destination == *source)
                return {};

            const auto destinationStatus = fs::symlink_status(destination, error);
            if (error && error != std::errc::no_such_file_or_directory)
                return error;
            if (!error && destinationStatus.type() != fs::file_type::not_found)
                return std::make_error_code(std::errc::file_exists);

            error.clear();
            fs::rename(*source, destination, error);
            return error;
        } catch (const fs::filesystem_error& error) {
            return error.code();
        }
    }

    std::error_code MoveAssetEntry(const ProjectPaths& paths,
                                   const std::filesystem::path& sourceRelativePath,
                                   const std::filesystem::path& destinationRelativeDirectory) {
        namespace fs = std::filesystem;

        if (sourceRelativePath.empty() || sourceRelativePath.filename().empty() ||
            sourceRelativePath.filename() == "." || sourceRelativePath.filename() == "..")
            return std::make_error_code(std::errc::invalid_argument);

        try {
            const auto source = paths.ResolveAssetPath(sourceRelativePath);
            const auto destinationDirectory = paths.ResolveAssetPath(destinationRelativeDirectory);
            if (!source || !destinationDirectory)
                return std::make_error_code(std::errc::permission_denied);
            if (*source == paths.GetAssetRoot())
                return std::make_error_code(std::errc::invalid_argument);

            std::error_code error;
            const auto sourceStatus =
                fs::symlink_status(paths.GetAssetRoot() / sourceRelativePath, error);
            if (error)
                return error;
            if (sourceStatus.type() == fs::file_type::not_found)
                return std::make_error_code(std::errc::no_such_file_or_directory);
            if (fs::is_symlink(sourceStatus))
                return std::make_error_code(std::errc::operation_not_supported);

            if (!fs::is_directory(*destinationDirectory, error))
                return error ? error : std::make_error_code(std::errc::not_a_directory);

            if (fs::is_directory(sourceStatus)) {
                const fs::path relative = destinationDirectory->lexically_relative(*source);
                if (!relative.empty() && *relative.begin() != "..")
                    return std::make_error_code(std::errc::invalid_argument);
            }

            const fs::path destination = *destinationDirectory / source->filename();
            if (destination == *source)
                return {};

            const auto destinationStatus = fs::symlink_status(destination, error);
            if (error && error != std::errc::no_such_file_or_directory)
                return error;
            if (!error && destinationStatus.type() != fs::file_type::not_found)
                return std::make_error_code(std::errc::file_exists);

            error.clear();
            fs::rename(*source, destination, error);
            return error;
        } catch (const fs::filesystem_error& error) {
            return error.code();
        }
    }

    std::error_code DeleteAssetEntry(const ProjectPaths& paths,
                                     const std::filesystem::path& sourceRelativePath) {
        namespace fs = std::filesystem;

        if (sourceRelativePath.empty() || sourceRelativePath.has_root_path() ||
            sourceRelativePath.filename().empty() || sourceRelativePath.filename() == "." ||
            sourceRelativePath.filename() == "..")
            return std::make_error_code(std::errc::invalid_argument);

        try {
            const auto parent = paths.ResolveAssetPath(sourceRelativePath.parent_path());
            if (!parent)
                return std::make_error_code(std::errc::permission_denied);

            const fs::path target = *parent / sourceRelativePath.filename();
            std::error_code error;
            const auto status = fs::symlink_status(target, error);
            if (error)
                return error;
            if (fs::is_symlink(status))
                return std::make_error_code(std::errc::operation_not_supported);

            fs::remove_all(target, error);
            return error;
        } catch (const fs::filesystem_error& error) {
            return error.code();
        }
    }

    std::error_code DuplicateSceneFile(const ProjectPaths& paths,
                                       const std::filesystem::path& sourceRelativePath,
                                       const std::filesystem::path& duplicateFileName) {
        namespace fs = std::filesystem;
        if (sourceRelativePath.empty() || sourceRelativePath.has_root_path() ||
            sourceRelativePath.filename().empty() || sourceRelativePath.extension() != ".plscene" ||
            duplicateFileName.empty() || duplicateFileName == "." || duplicateFileName == ".." ||
            duplicateFileName.has_root_path() || duplicateFileName.has_parent_path() ||
            duplicateFileName.extension() != ".plscene") {
            return std::make_error_code(std::errc::invalid_argument);
        }

        try {
            const auto source = paths.ResolveAssetPath(sourceRelativePath);
            const auto folder = paths.ResolveAssetPath(EditorScenePaths::ScenesDirectory);
            if (!source || !folder) {
                return std::make_error_code(std::errc::permission_denied);
            }

            std::error_code error;
            const auto sourceStatus =
                fs::symlink_status(paths.GetAssetRoot() / sourceRelativePath, error);
            if (error) {
                return error;
            }
            if (fs::is_symlink(sourceStatus)) {
                return std::make_error_code(std::errc::operation_not_supported);
            }
            if (!fs::is_regular_file(sourceStatus)) {
                return std::make_error_code(std::errc::invalid_argument);
            }

            const fs::path destination = *folder / duplicateFileName;
            const bool copied = fs::copy_file(*source, destination, fs::copy_options::none, error);
            if (error) {
                return error;
            }
            if (!copied) {
                return std::make_error_code(std::errc::file_exists);
            }

            return {};
        } catch (const fs::filesystem_error& error) {
            return error.code();
        }
    }
}
