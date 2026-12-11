#include <chrono>
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <stdexcept>
#include <string>
#include <system_error>

#include "ProjectLight/Assets/ProjectPath.h"

TEST(ProjectLightSmokeTests, TestFrameworkWorks) {
    EXPECT_EQ(1 + 1, 2);
}

namespace ProjectLight
{
    namespace
    {
        namespace fs = std::filesystem;

        class ProjectPathTests : public testing::Test
        {
        protected:
            void SetUp() override {
                const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
                m_TempRoot = fs::path{testing::TempDir()} /
                             ("ProjectLight_ProjectPathTests_" + std::to_string(stamp));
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

    TEST_F(ProjectPathTests, StoresCanonicalRootsAndResolvesMissingAsset) {
        const ProjectPaths paths{m_ProjectRoot / ".", "Assets"};

        EXPECT_EQ(paths.GetProjectRoot(), fs::canonical(m_ProjectRoot));
        EXPECT_EQ(paths.GetAssetRoot(), fs::canonical(m_AssetRoot));

        const auto resolved = paths.ResolveAssetPath(fs::path{"Models"} / "new.mesh");
        ASSERT_TRUE(resolved.has_value());
        EXPECT_EQ(*resolved, fs::weakly_canonical(m_AssetRoot / "Models" / "new.mesh"));
    }

    TEST_F(ProjectPathTests, RejectsParentTraversalAndAbsoluteAssetPaths) {
        const ProjectPaths paths{m_ProjectRoot, "Assets"};

        EXPECT_FALSE(paths.ResolveAssetPath(fs::path{".."} / "Outside").has_value());
        EXPECT_FALSE(paths.ResolveAssetPath(fs::path{".."} / "AssetsExtra" / "file").has_value());
        EXPECT_FALSE(paths.ResolveAssetPath(m_AssetRoot / "file").has_value());
    }

    TEST_F(ProjectPathTests, RejectsInvalidRootConfiguration) {
        EXPECT_THROW(ProjectPaths(m_ProjectRoot, fs::path{}), std::invalid_argument);
        EXPECT_THROW(ProjectPaths(m_ProjectRoot, m_AssetRoot), std::invalid_argument);
        EXPECT_THROW(ProjectPaths(m_ProjectRoot, ".."), std::invalid_argument);
        EXPECT_THROW(ProjectPaths(m_TempRoot / "MissingProject", "Assets"), fs::filesystem_error);
        EXPECT_THROW(ProjectPaths(m_ProjectRoot, "MissingAssets"), fs::filesystem_error);

        const auto filePath = m_ProjectRoot / "file";
        std::ofstream{filePath}.put('x');
        EXPECT_THROW(ProjectPaths(filePath, "Assets"), std::invalid_argument);
        EXPECT_THROW(ProjectPaths(m_ProjectRoot, "file"), std::invalid_argument);
    }

    TEST_F(ProjectPathTests, RejectsSymlinkThatEscapesAssetRoot) {
        const auto outside = m_TempRoot / "Outside";
        ASSERT_TRUE(fs::create_directory(outside));

        std::error_code error;
        fs::create_directory_symlink(outside, m_AssetRoot / "Link", error);
        if (error)
            GTEST_SKIP() << "Directory symlink unavailable: " << error.message();

        const ProjectPaths paths{m_ProjectRoot, "Assets"};
        EXPECT_FALSE(paths.ResolveAssetPath(fs::path{"Link"} / "new.mesh").has_value());
    }

    TEST_F(ProjectPathTests, RejectsAssetRootSymlinkOutsideProject) {
        const auto outside = m_TempRoot / "Outside";
        ASSERT_TRUE(fs::create_directory(outside));

        std::error_code error;
        fs::create_directory_symlink(outside, m_ProjectRoot / "ExternalAssets", error);
        if (error)
            GTEST_SKIP() << "Directory symlink unavailable: " << error.message();

        EXPECT_THROW(ProjectPaths(m_ProjectRoot, "ExternalAssets"), std::invalid_argument);
    }
}
