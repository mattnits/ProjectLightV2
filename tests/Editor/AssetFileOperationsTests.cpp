#include <chrono>
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <string>
#include <system_error>

#include "ProjectLight/Assets/ProjectPath.h"
#include "ProjectLight/Editor/Assets/AssetFileOperations.h"

namespace ProjectLight
{
    namespace
    {
        namespace fs = std::filesystem;

        class AssetFileOperationsTests : public testing::Test
        {
        protected:
            void SetUp() override {
                const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
                m_TempRoot = fs::path{testing::TempDir()} /
                             ("ProjectLight_AssetFileOperationsTests_" + std::to_string(stamp));
                m_OwnsTempRoot = fs::create_directory(m_TempRoot);
                ASSERT_TRUE(m_OwnsTempRoot);

                m_ProjectRoot = m_TempRoot / "Project";
                m_AssetRoot = m_ProjectRoot / "Assets";
                ASSERT_TRUE(fs::create_directories(m_AssetRoot));
            }

            void TearDown() override {
                if (!m_OwnsTempRoot)
                    return;

                std::error_code error;
                fs::remove_all(m_TempRoot, error);
                EXPECT_FALSE(error) << error.message();
            }

            fs::path m_TempRoot;
            fs::path m_ProjectRoot;
            fs::path m_AssetRoot;

        private:
            bool m_OwnsTempRoot = false;
        };
    }

    TEST_F(AssetFileOperationsTests, CreatesFolderAtRootAndWithinExistingFolder) {
        const ProjectPaths paths{m_ProjectRoot, "Assets"};

        EXPECT_FALSE(CreateAssetDirectory(paths, fs::path{}, "Models"));
        EXPECT_TRUE(fs::is_directory(m_AssetRoot / "Models"));
        EXPECT_FALSE(CreateAssetDirectory(paths, "Models", "Props"));
        EXPECT_TRUE(fs::is_directory(m_AssetRoot / "Models" / "Props"));
    }

    TEST_F(AssetFileOperationsTests, RejectsInvalidNamesWithoutCreatingDirectories) {
        const ProjectPaths paths{m_ProjectRoot, "Assets"};

        EXPECT_EQ(CreateAssetDirectory(paths, fs::path{}, fs::path{}), std::errc::invalid_argument);
        EXPECT_EQ(CreateAssetDirectory(paths, fs::path{}, "."), std::errc::invalid_argument);
        EXPECT_EQ(CreateAssetDirectory(paths, fs::path{}, ".."), std::errc::invalid_argument);
        EXPECT_EQ(CreateAssetDirectory(paths, fs::path{}, fs::path{"Nested"} / "Child"),
                  std::errc::invalid_argument);
        EXPECT_EQ(CreateAssetDirectory(paths, fs::path{}, m_TempRoot / "Outside"),
                  std::errc::invalid_argument);
        EXPECT_FALSE(fs::exists(m_AssetRoot / "Nested"));
        EXPECT_FALSE(fs::exists(m_TempRoot / "Outside"));
    }

    TEST_F(AssetFileOperationsTests, ExistingFolderOrFileReportsConflict) {
        const ProjectPaths paths{m_ProjectRoot, "Assets"};
        ASSERT_TRUE(fs::create_directory(m_AssetRoot / "Models"));
        std::ofstream file{m_AssetRoot / "asset.txt"};
        ASSERT_TRUE(file.is_open());
        file.close();

        EXPECT_EQ(CreateAssetDirectory(paths, fs::path{}, "Models"), std::errc::file_exists);
        EXPECT_EQ(CreateAssetDirectory(paths, fs::path{}, "asset.txt"), std::errc::file_exists);
        EXPECT_TRUE(fs::is_directory(m_AssetRoot / "Models"));
        EXPECT_TRUE(fs::is_regular_file(m_AssetRoot / "asset.txt"));
    }

    TEST_F(AssetFileOperationsTests, RejectsParentsOutsideRootOrWithoutDirectory) {
        ASSERT_TRUE(fs::create_directory(m_ProjectRoot / "Outside"));
        std::ofstream file{m_AssetRoot / "asset.txt"};
        ASSERT_TRUE(file.is_open());
        file.close();
        const ProjectPaths paths{m_ProjectRoot, "Assets"};

        EXPECT_EQ(CreateAssetDirectory(paths, "../Outside", "Child"), std::errc::permission_denied);
        EXPECT_EQ(CreateAssetDirectory(paths, m_AssetRoot, "Child"), std::errc::permission_denied);
        EXPECT_EQ(CreateAssetDirectory(paths, "asset.txt", "Child"), std::errc::not_a_directory);
        EXPECT_TRUE(CreateAssetDirectory(paths, "Missing", "Child"));
        EXPECT_FALSE(fs::exists(m_ProjectRoot / "Outside" / "Child"));
        EXPECT_FALSE(fs::exists(m_AssetRoot / "Child"));
    }

    TEST_F(AssetFileOperationsTests, RejectsSymlinkParentThatEscapesRoot) {
        const auto outside = m_TempRoot / "Outside";
        ASSERT_TRUE(fs::create_directory(outside));

        std::error_code error;
        fs::create_directory_symlink(outside, m_AssetRoot / "Link", error);
        if (error)
            GTEST_SKIP() << "Directory symlink unavailable: " << error.message();

        const ProjectPaths paths{m_ProjectRoot, "Assets"};
        EXPECT_EQ(CreateAssetDirectory(paths, "Link", "Child"), std::errc::permission_denied);
        EXPECT_FALSE(fs::exists(outside / "Child"));
    }

    TEST_F(AssetFileOperationsTests, RenamesFileWithinItsParentDirectory) {
        std::ofstream file{m_AssetRoot / "old.txt"};
        ASSERT_TRUE(file.is_open());
        file << "payload";
        file.close();
        const ProjectPaths paths{m_ProjectRoot, "Assets"};

        EXPECT_FALSE(RenameAssetEntry(paths, "old.txt", "new.txt"));
        EXPECT_FALSE(fs::exists(m_AssetRoot / "old.txt"));
        std::ifstream renamed{m_AssetRoot / "new.txt"};
        ASSERT_TRUE(renamed.is_open());
        std::string contents;
        renamed >> contents;
        EXPECT_EQ(contents, "payload");
    }

    TEST_F(AssetFileOperationsTests, RenamesDirectoryWithItsContents) {
        ASSERT_TRUE(fs::create_directories(m_AssetRoot / "Old" / "Nested"));
        std::ofstream file{m_AssetRoot / "Old" / "Nested" / "asset.txt"};
        ASSERT_TRUE(file.is_open());
        file.close();
        const ProjectPaths paths{m_ProjectRoot, "Assets"};

        EXPECT_FALSE(RenameAssetEntry(paths, "Old", "New"));
        EXPECT_FALSE(fs::exists(m_AssetRoot / "Old"));
        EXPECT_TRUE(fs::is_regular_file(m_AssetRoot / "New" / "Nested" / "asset.txt"));
    }

    TEST_F(AssetFileOperationsTests, RenameToSameNameSucceedsWithoutChangingFile) {
        std::ofstream file{m_AssetRoot / "asset.txt"};
        ASSERT_TRUE(file.is_open());
        file.close();
        const ProjectPaths paths{m_ProjectRoot, "Assets"};

        EXPECT_FALSE(RenameAssetEntry(paths, "asset.txt", "asset.txt"));
        EXPECT_TRUE(fs::is_regular_file(m_AssetRoot / "asset.txt"));
    }

    TEST_F(AssetFileOperationsTests, RenameRejectsExistingDestinationWithoutOverwriting) {
        std::ofstream source{m_AssetRoot / "source.txt"};
        ASSERT_TRUE(source.is_open());
        source << "source";
        source.close();
        std::ofstream destination{m_AssetRoot / "taken.txt"};
        ASSERT_TRUE(destination.is_open());
        destination << "original";
        destination.close();
        const ProjectPaths paths{m_ProjectRoot, "Assets"};

        EXPECT_EQ(RenameAssetEntry(paths, "source.txt", "taken.txt"), std::errc::file_exists);
        EXPECT_TRUE(fs::exists(m_AssetRoot / "source.txt"));
        std::ifstream unchanged{m_AssetRoot / "taken.txt"};
        std::string contents;
        unchanged >> contents;
        EXPECT_EQ(contents, "original");
    }

    TEST_F(AssetFileOperationsTests, RenameRejectsInvalidOrEscapingPaths) {
        ASSERT_TRUE(fs::create_directory(m_ProjectRoot / "Outside"));
        std::ofstream file{m_AssetRoot / "asset.txt"};
        ASSERT_TRUE(file.is_open());
        file.close();
        const ProjectPaths paths{m_ProjectRoot, "Assets"};

        EXPECT_EQ(RenameAssetEntry(paths, fs::path{}, "New"), std::errc::invalid_argument);
        EXPECT_EQ(RenameAssetEntry(paths, ".", "New"), std::errc::invalid_argument);
        EXPECT_EQ(RenameAssetEntry(paths, "asset.txt", ".."), std::errc::invalid_argument);
        EXPECT_EQ(RenameAssetEntry(paths, "asset.txt", fs::path{"Nested"} / "New"),
                  std::errc::invalid_argument);
        EXPECT_EQ(RenameAssetEntry(paths, "../Outside", "New"), std::errc::permission_denied);
        EXPECT_EQ(RenameAssetEntry(paths, "Missing", "New"), std::errc::no_such_file_or_directory);
        EXPECT_TRUE(fs::exists(m_AssetRoot / "asset.txt"));
        EXPECT_FALSE(fs::exists(m_ProjectRoot / "Outside" / "New"));
    }

    TEST_F(AssetFileOperationsTests, RenameRejectsFinalSymlinkInsteadOfRenamingTarget) {
        std::ofstream file{m_AssetRoot / "target.txt"};
        ASSERT_TRUE(file.is_open());
        file.close();

        std::error_code error;
        fs::create_symlink(m_AssetRoot / "target.txt", m_AssetRoot / "link.txt", error);
        if (error)
            GTEST_SKIP() << "File symlink unavailable: " << error.message();

        const ProjectPaths paths{m_ProjectRoot, "Assets"};
        EXPECT_EQ(RenameAssetEntry(paths, "link.txt", "renamed.txt"),
                  std::errc::operation_not_supported);
        EXPECT_TRUE(fs::is_regular_file(m_AssetRoot / "target.txt"));
        EXPECT_TRUE(fs::is_symlink(m_AssetRoot / "link.txt"));
    }

    TEST_F(AssetFileOperationsTests, MovesFileToAnotherAssetDirectory) {
        ASSERT_TRUE(fs::create_directory(m_AssetRoot / "Destination"));
        std::ofstream file{m_AssetRoot / "asset.txt"};
        ASSERT_TRUE(file.is_open());
        file << "payload";
        file.close();
        const ProjectPaths paths{m_ProjectRoot, "Assets"};

        EXPECT_FALSE(MoveAssetEntry(paths, "asset.txt", "Destination"));
        EXPECT_FALSE(fs::exists(m_AssetRoot / "asset.txt"));
        std::ifstream moved{m_AssetRoot / "Destination" / "asset.txt"};
        ASSERT_TRUE(moved.is_open());
        std::string contents;
        moved >> contents;
        EXPECT_EQ(contents, "payload");
    }

    TEST_F(AssetFileOperationsTests, MovesDirectoryWithContentsToSibling) {
        ASSERT_TRUE(fs::create_directories(m_AssetRoot / "Source" / "Nested"));
        ASSERT_TRUE(fs::create_directory(m_AssetRoot / "Target"));
        std::ofstream file{m_AssetRoot / "Source" / "Nested" / "asset.txt"};
        ASSERT_TRUE(file.is_open());
        file.close();
        const ProjectPaths paths{m_ProjectRoot, "Assets"};

        EXPECT_FALSE(MoveAssetEntry(paths, "Source", "Target"));
        EXPECT_FALSE(fs::exists(m_AssetRoot / "Source"));
        EXPECT_TRUE(
            fs::is_regular_file(m_AssetRoot / "Target" / "Source" / "Nested" / "asset.txt"));
    }

    TEST_F(AssetFileOperationsTests, MovesNestedFileBackToAssetRoot) {
        ASSERT_TRUE(fs::create_directory(m_AssetRoot / "Folder"));
        std::ofstream file{m_AssetRoot / "Folder" / "asset.txt"};
        ASSERT_TRUE(file.is_open());
        file.close();
        const ProjectPaths paths{m_ProjectRoot, "Assets"};

        EXPECT_FALSE(MoveAssetEntry(paths, fs::path{"Folder"} / "asset.txt", fs::path{}));
        EXPECT_TRUE(fs::is_regular_file(m_AssetRoot / "asset.txt"));
        EXPECT_FALSE(fs::exists(m_AssetRoot / "Folder" / "asset.txt"));
    }

    TEST_F(AssetFileOperationsTests, MoveToCurrentParentIsNoOp) {
        std::ofstream file{m_AssetRoot / "asset.txt"};
        ASSERT_TRUE(file.is_open());
        file.close();
        const ProjectPaths paths{m_ProjectRoot, "Assets"};

        EXPECT_FALSE(MoveAssetEntry(paths, "asset.txt", fs::path{}));
        EXPECT_TRUE(fs::is_regular_file(m_AssetRoot / "asset.txt"));
    }

    TEST_F(AssetFileOperationsTests, MoveRejectsExistingDestinationWithoutOverwriting) {
        ASSERT_TRUE(fs::create_directory(m_AssetRoot / "From"));
        ASSERT_TRUE(fs::create_directory(m_AssetRoot / "To"));
        std::ofstream source{m_AssetRoot / "From" / "asset.txt"};
        ASSERT_TRUE(source.is_open());
        source << "source";
        source.close();
        std::ofstream destination{m_AssetRoot / "To" / "asset.txt"};
        ASSERT_TRUE(destination.is_open());
        destination << "original";
        destination.close();
        const ProjectPaths paths{m_ProjectRoot, "Assets"};

        EXPECT_EQ(MoveAssetEntry(paths, fs::path{"From"} / "asset.txt", "To"),
                  std::errc::file_exists);
        EXPECT_TRUE(fs::exists(m_AssetRoot / "From" / "asset.txt"));
        std::ifstream unchanged{m_AssetRoot / "To" / "asset.txt"};
        std::string contents;
        unchanged >> contents;
        EXPECT_EQ(contents, "original");
    }

    TEST_F(AssetFileOperationsTests, MoveRejectsFolderAsItsOwnDestinationOrDescendant) {
        ASSERT_TRUE(fs::create_directories(m_AssetRoot / "Folder" / "Child"));
        const ProjectPaths paths{m_ProjectRoot, "Assets"};

        EXPECT_EQ(MoveAssetEntry(paths, "Folder", "Folder"), std::errc::invalid_argument);
        EXPECT_EQ(MoveAssetEntry(paths, "Folder", fs::path{"Folder"} / "Child"),
                  std::errc::invalid_argument);
        EXPECT_TRUE(fs::is_directory(m_AssetRoot / "Folder" / "Child"));
        EXPECT_FALSE(fs::exists(m_AssetRoot / "Folder" / "Child" / "Folder"));
    }

    TEST_F(AssetFileOperationsTests, MoveRejectsInvalidSourceAndDestination) {
        ASSERT_TRUE(fs::create_directory(m_ProjectRoot / "Outside"));
        std::ofstream file{m_AssetRoot / "asset.txt"};
        ASSERT_TRUE(file.is_open());
        file.close();
        const ProjectPaths paths{m_ProjectRoot, "Assets"};

        EXPECT_EQ(MoveAssetEntry(paths, fs::path{}, fs::path{}), std::errc::invalid_argument);
        EXPECT_EQ(MoveAssetEntry(paths, "../Outside", fs::path{}), std::errc::permission_denied);
        EXPECT_EQ(MoveAssetEntry(paths, "asset.txt", "../Outside"), std::errc::permission_denied);
        EXPECT_EQ(MoveAssetEntry(paths, "asset.txt", "asset.txt"), std::errc::not_a_directory);
        EXPECT_TRUE(MoveAssetEntry(paths, "asset.txt", "Missing"));
        EXPECT_TRUE(fs::is_regular_file(m_AssetRoot / "asset.txt"));
        EXPECT_FALSE(fs::exists(m_ProjectRoot / "Outside" / "asset.txt"));
    }

    TEST_F(AssetFileOperationsTests, DeletesFileFromAssetRoot) {
        std::ofstream file{m_AssetRoot / "asset.txt"};
        ASSERT_TRUE(file.is_open());
        file.close();
        const ProjectPaths paths{m_ProjectRoot, "Assets"};

        EXPECT_FALSE(DeleteAssetEntry(paths, "asset.txt"));
        EXPECT_FALSE(fs::exists(m_AssetRoot / "asset.txt"));
        EXPECT_TRUE(fs::is_directory(m_AssetRoot));
    }

    TEST_F(AssetFileOperationsTests, DeletesDirectoryAndNestedContents) {
        ASSERT_TRUE(fs::create_directories(m_AssetRoot / "Folder" / "Nested"));
        std::ofstream file{m_AssetRoot / "Folder" / "Nested" / "asset.txt"};
        ASSERT_TRUE(file.is_open());
        file.close();
        const ProjectPaths paths{m_ProjectRoot, "Assets"};

        EXPECT_FALSE(DeleteAssetEntry(paths, "Folder"));
        EXPECT_FALSE(fs::exists(m_AssetRoot / "Folder"));
        EXPECT_TRUE(fs::is_directory(m_AssetRoot));
    }

    TEST_F(AssetFileOperationsTests, DeleteRejectsRootAndOutsidePaths) {
        ASSERT_TRUE(fs::create_directory(m_ProjectRoot / "Outside"));
        std::ofstream outside{m_ProjectRoot / "Outside" / "asset.txt"};
        ASSERT_TRUE(outside.is_open());
        outside.close();
        const ProjectPaths paths{m_ProjectRoot, "Assets"};

        EXPECT_EQ(DeleteAssetEntry(paths, fs::path{}), std::errc::invalid_argument);
        EXPECT_EQ(DeleteAssetEntry(paths, "."), std::errc::invalid_argument);
        EXPECT_EQ(DeleteAssetEntry(paths, ".."), std::errc::invalid_argument);
        EXPECT_EQ(DeleteAssetEntry(paths, "../Outside/asset.txt"), std::errc::permission_denied);
        EXPECT_EQ(DeleteAssetEntry(paths, m_ProjectRoot / "Outside" / "asset.txt"),
                  std::errc::invalid_argument);
        EXPECT_TRUE(fs::is_directory(m_AssetRoot));
        EXPECT_TRUE(fs::is_regular_file(m_ProjectRoot / "Outside" / "asset.txt"));
    }

    TEST_F(AssetFileOperationsTests, DeleteMissingEntryReportsError) {
        const ProjectPaths paths{m_ProjectRoot, "Assets"};

        EXPECT_EQ(DeleteAssetEntry(paths, "missing.txt"), std::errc::no_such_file_or_directory);
        EXPECT_TRUE(fs::is_directory(m_AssetRoot));
    }

    TEST_F(AssetFileOperationsTests, DeleteRejectsSymlinkWithoutDeletingTarget) {
        std::ofstream target{m_AssetRoot / "target.txt"};
        ASSERT_TRUE(target.is_open());
        target.close();

        std::error_code error;
        fs::create_symlink(m_AssetRoot / "target.txt", m_AssetRoot / "link.txt", error);
        if (error)
            GTEST_SKIP() << "File symlink unavailable: " << error.message();

        const ProjectPaths paths{m_ProjectRoot, "Assets"};
        EXPECT_EQ(DeleteAssetEntry(paths, "link.txt"), std::errc::operation_not_supported);
        EXPECT_TRUE(fs::is_regular_file(m_AssetRoot / "target.txt"));
        EXPECT_TRUE(fs::is_symlink(m_AssetRoot / "link.txt"));
    }
}
