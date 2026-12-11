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
                if (!m_OwnsTempRoot) {
                    return;
                }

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
        if (error) {
            GTEST_SKIP() << "Directory symlink unavailable: " << error.message();
        }

        const ProjectPaths paths{m_ProjectRoot, "Assets"};
        ContentBrowserPanel browser{paths};
        EXPECT_FALSE(browser.NavigateTo("Link"));
        EXPECT_TRUE(browser.GetCurrentRelativeDirectory().empty());
    }

    TEST_F(ContentBrowserPanelTests, SearchFindsNestedFilesIgnoringAsciiCase) {
        ASSERT_TRUE(fs::create_directories(m_AssetRoot / "Models" / "Props"));
        ASSERT_TRUE(fs::create_directory(m_AssetRoot / "Textures"));
        std::ofstream{m_AssetRoot / "Models" / "Props" / "Tree.GLB"}.put('m');
        std::ofstream{m_AssetRoot / "Textures" / "tree.png"}.put('t');
        std::ofstream{m_AssetRoot / "Models" / "Props" / "rock.obj"}.put('r');

        const ProjectPaths paths{m_ProjectRoot, "Assets"};
        ContentBrowserPanel browser{paths};
        const auto results = browser.SearchAssets("tReE");

        ASSERT_FALSE(results.Error) << results.Error.message();
        ASSERT_EQ(results.Entries.size(), 2U);
        EXPECT_EQ(results.Entries[0].RelativePath, fs::path{"Models"} / "Props" / "Tree.GLB");
        EXPECT_EQ(results.Entries[1].RelativePath, fs::path{"Textures"} / "tree.png");
    }

    TEST_F(ContentBrowserPanelTests, SearchMatchesFullRelativePathAndFolders) {
        ASSERT_TRUE(fs::create_directories(m_AssetRoot / "Models" / "Props"));
        std::ofstream{m_AssetRoot / "Models" / "Props" / "rock.obj"}.put('r');
        std::ofstream{m_AssetRoot / "Models" / "Props" / "tree.glb"}.put('t');

        const ProjectPaths paths{m_ProjectRoot, "Assets"};
        ContentBrowserPanel browser{paths};
        const auto results = browser.SearchAssets("MODELS/PROPS");

        ASSERT_FALSE(results.Error) << results.Error.message();
        ASSERT_EQ(results.Entries.size(), 3U);
        EXPECT_EQ(results.Entries[0].RelativePath, fs::path{"Models"} / "Props");
        EXPECT_TRUE(results.Entries[0].IsDirectory);
        EXPECT_EQ(results.Entries[1].RelativePath, fs::path{"Models"} / "Props" / "rock.obj");
        EXPECT_EQ(results.Entries[2].RelativePath, fs::path{"Models"} / "Props" / "tree.glb");
    }

    TEST_F(ContentBrowserPanelTests, SearchSortsFoldersBeforeFilesByRelativePath) {
        ASSERT_TRUE(fs::create_directory(m_AssetRoot / "Zebra"));
        ASSERT_TRUE(fs::create_directory(m_AssetRoot / "Alpha"));
        std::ofstream{m_AssetRoot / "zeta.txt"}.put('z');
        std::ofstream{m_AssetRoot / "alpha.txt"}.put('a');

        const ProjectPaths paths{m_ProjectRoot, "Assets"};
        ContentBrowserPanel browser{paths};
        const auto results = browser.SearchAssets("a");

        ASSERT_FALSE(results.Error) << results.Error.message();
        ASSERT_EQ(results.Entries.size(), 4U);
        EXPECT_EQ(results.Entries[0].RelativePath, fs::path{"Alpha"});
        EXPECT_EQ(results.Entries[1].RelativePath, fs::path{"Zebra"});
        EXPECT_EQ(results.Entries[2].RelativePath, fs::path{"alpha.txt"});
        EXPECT_EQ(results.Entries[3].RelativePath, fs::path{"zeta.txt"});
    }

    TEST_F(ContentBrowserPanelTests, EmptySearchUsesCurrentDirectoryAndNoMatchIsEmpty) {
        ASSERT_TRUE(fs::create_directory(m_AssetRoot / "Models"));
        std::ofstream{m_AssetRoot / "Models" / "tree.glb"}.put('t');
        std::ofstream{m_AssetRoot / "root.txt"}.put('r');

        const ProjectPaths paths{m_ProjectRoot, "Assets"};
        ContentBrowserPanel browser{paths};
        ASSERT_TRUE(browser.NavigateTo("Models"));

        const auto emptyQuery = browser.SearchAssets("");
        ASSERT_FALSE(emptyQuery.Error) << emptyQuery.Error.message();
        ASSERT_EQ(emptyQuery.Entries.size(), 1U);
        EXPECT_EQ(emptyQuery.Entries[0].RelativePath, fs::path{"Models"} / "tree.glb");

        const auto noMatch = browser.SearchAssets("nothing-matches");
        EXPECT_FALSE(noMatch.Error);
        EXPECT_TRUE(noMatch.Entries.empty());
    }

    TEST_F(ContentBrowserPanelTests, SearchReportsMissingAssetRootWithoutPartialResults) {
        const ProjectPaths paths{m_ProjectRoot, "Assets"};
        ContentBrowserPanel browser{paths};
        ASSERT_GT(fs::remove_all(m_AssetRoot), 0U);

        const auto results = browser.SearchAssets("tree");
        EXPECT_TRUE(results.Error);
        EXPECT_TRUE(results.Entries.empty());
    }
}
