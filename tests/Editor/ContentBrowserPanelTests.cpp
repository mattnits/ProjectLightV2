#include <chrono>
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <string>
#include <system_error>

#include "ProjectLight/Assets/ProjectPath.h"
#include "ProjectLight/Editor/Panels/ContentBrowserPanel.h"

namespace ProjectLight
{
    namespace
    {
        namespace fs = std::filesystem;

        class ContentBrowserPanelTests : public testing::Test
        {
        protected:
            void SetUp() override {
                const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
                m_TempRoot = fs::path{testing::TempDir()} /
                             ("ProjectLight_ContentBrowserTests_" + std::to_string(stamp));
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

    TEST_F(ContentBrowserPanelTests, StartsAtRootAndCannotGoAboveIt) {
        const ProjectPaths paths{m_ProjectRoot, "Assets"};
        ContentBrowserPanel browser{paths};

        EXPECT_TRUE(browser.GetCurrentRelativeDirectory().empty());
        EXPECT_FALSE(browser.NavigateUp());
        EXPECT_TRUE(browser.NavigateTo(fs::path{}));
        EXPECT_TRUE(browser.GetCurrentRelativeDirectory().empty());
    }

    TEST_F(ContentBrowserPanelTests, NavigatesNestedDirectoriesAndBackToRoot) {
        ASSERT_TRUE(fs::create_directories(m_AssetRoot / "Models" / "Props"));
        const ProjectPaths paths{m_ProjectRoot, "Assets"};
        ContentBrowserPanel browser{paths};

        ASSERT_TRUE(browser.NavigateTo(fs::path{"Models"} / "Props"));
        EXPECT_EQ(browser.GetCurrentRelativeDirectory(), fs::path{"Models"} / "Props");

        ASSERT_TRUE(browser.NavigateUp());
        EXPECT_EQ(browser.GetCurrentRelativeDirectory(), fs::path{"Models"});
        ASSERT_TRUE(browser.NavigateUp());
        EXPECT_TRUE(browser.GetCurrentRelativeDirectory().empty());
        EXPECT_FALSE(browser.NavigateUp());
    }

    TEST_F(ContentBrowserPanelTests, RejectsFilesMissingFoldersAndEscapesWithoutChangingDirectory) {
        ASSERT_TRUE(fs::create_directory(m_AssetRoot / "Models"));
        ASSERT_TRUE(fs::create_directory(m_ProjectRoot / "AssetsExtra"));
        std::ofstream output{m_AssetRoot / "file.txt"};
        ASSERT_TRUE(output.is_open());
        output.close();

        const ProjectPaths paths{m_ProjectRoot, "Assets"};
        ContentBrowserPanel browser{paths};
        ASSERT_TRUE(browser.NavigateTo("Models"));

        EXPECT_FALSE(browser.NavigateTo("Missing"));
        EXPECT_FALSE(browser.NavigateTo("file.txt"));
        EXPECT_FALSE(browser.NavigateTo(fs::path{".."} / "AssetsExtra"));
        EXPECT_FALSE(browser.NavigateTo(m_AssetRoot / "Models"));
        EXPECT_EQ(browser.GetCurrentRelativeDirectory(), fs::path{"Models"});
    }

    TEST_F(ContentBrowserPanelTests, NormalizesDirectoryAfterTraversalWithinRoot) {
        ASSERT_TRUE(fs::create_directory(m_AssetRoot / "Models"));
        ASSERT_TRUE(fs::create_directory(m_AssetRoot / "Textures"));
        const ProjectPaths paths{m_ProjectRoot, "Assets"};
        ContentBrowserPanel browser{paths};

        ASSERT_TRUE(browser.NavigateTo(fs::path{"Models"} / ".." / "Textures"));
        EXPECT_EQ(browser.GetCurrentRelativeDirectory(), fs::path{"Textures"});
    }

    TEST_F(ContentBrowserPanelTests, ListsFoldersBeforeFilesAndSortsEachGroup) {
        ASSERT_TRUE(fs::create_directory(m_AssetRoot / "Zebra"));
        ASSERT_TRUE(fs::create_directory(m_AssetRoot / "Audio"));
        std::ofstream{m_AssetRoot / "z.txt"}.put('z');
        std::ofstream{m_AssetRoot / "a.txt"}.put('a');

        const ProjectPaths paths{m_ProjectRoot, "Assets"};
        ContentBrowserPanel browser{paths};
        const auto listing = browser.ListCurrentDirectory();

        ASSERT_FALSE(listing.Error) << listing.Error.message();
        ASSERT_EQ(listing.Entries.size(), 4U);
        EXPECT_EQ(listing.Entries[0].RelativePath, fs::path{"Audio"});
        EXPECT_TRUE(listing.Entries[0].IsDirectory);
        EXPECT_EQ(listing.Entries[1].RelativePath, fs::path{"Zebra"});
        EXPECT_TRUE(listing.Entries[1].IsDirectory);
        EXPECT_EQ(listing.Entries[2].RelativePath, fs::path{"a.txt"});
        EXPECT_FALSE(listing.Entries[2].IsDirectory);
        EXPECT_EQ(listing.Entries[3].RelativePath, fs::path{"z.txt"});
        EXPECT_FALSE(listing.Entries[3].IsDirectory);
    }

    TEST_F(ContentBrowserPanelTests, ListsNestedEntriesRelativeToAssetRoot) {
        ASSERT_TRUE(fs::create_directories(m_AssetRoot / "Models" / "Props"));
        std::ofstream{m_AssetRoot / "Models" / "mesh.obj"}.put('m');

        const ProjectPaths paths{m_ProjectRoot, "Assets"};
        ContentBrowserPanel browser{paths};
        ASSERT_TRUE(browser.NavigateTo("Models"));
        const auto listing = browser.ListCurrentDirectory();

        ASSERT_FALSE(listing.Error) << listing.Error.message();
        ASSERT_EQ(listing.Entries.size(), 2U);
        EXPECT_EQ(listing.Entries[0].RelativePath, fs::path{"Models"} / "Props");
        EXPECT_TRUE(listing.Entries[0].IsDirectory);
        EXPECT_EQ(listing.Entries[1].RelativePath, fs::path{"Models"} / "mesh.obj");
        EXPECT_FALSE(listing.Entries[1].IsDirectory);
    }

    TEST_F(ContentBrowserPanelTests, ReportsMissingCurrentDirectoryWithoutPartialEntries) {
        ASSERT_TRUE(fs::create_directory(m_AssetRoot / "Gone"));
        const ProjectPaths paths{m_ProjectRoot, "Assets"};
        ContentBrowserPanel browser{paths};
        ASSERT_TRUE(browser.NavigateTo("Gone"));
        ASSERT_TRUE(fs::remove(m_AssetRoot / "Gone"));

        const auto listing = browser.ListCurrentDirectory();
        EXPECT_TRUE(listing.Error);
        EXPECT_TRUE(listing.Entries.empty());
    }

    TEST_F(ContentBrowserPanelTests, RejectsSymlinkThatEscapesAssetRoot) {
        const auto outside = m_TempRoot / "Outside";
        ASSERT_TRUE(fs::create_directory(outside));

        std::error_code error;
        fs::create_directory_symlink(outside, m_AssetRoot / "Link", error);
        if (error)
            GTEST_SKIP() << "Directory symlink unavailable: " << error.message();

        const ProjectPaths paths{m_ProjectRoot, "Assets"};
        ContentBrowserPanel browser{paths};
        EXPECT_FALSE(browser.NavigateTo("Link"));
        EXPECT_TRUE(browser.GetCurrentRelativeDirectory().empty());
    }
}
