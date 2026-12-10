#include <chrono>
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <string>
#include <system_error>

#include "ProjectLight/Assets/AssetRegistry.h"
#include "ProjectLight/Assets/ProjectPath.h"

namespace ProjectLight
{
    namespace
    {
        namespace fs = std::filesystem;

        class AssetRegistryTests : public testing::Test
        {
        protected:
            void SetUp() override {
                const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
                m_TempRoot = fs::path{testing::TempDir()} /
                             ("ProjectLight_AssetRegistryTests_" + std::to_string(stamp));
                m_OwnsTempRoot = fs::create_directory(m_TempRoot);
                ASSERT_TRUE(m_OwnsTempRoot);
                ASSERT_TRUE(fs::create_directories(m_TempRoot / "Assets" / "Models"));
            }

            void TearDown() override {
                if (!m_OwnsTempRoot)
                    return;

                std::error_code error;
                fs::remove_all(m_TempRoot, error);
                EXPECT_FALSE(error) << error.message();
            }

            fs::path m_TempRoot;

        private:
            bool m_OwnsTempRoot = false;
        };
    }

    TEST_F(AssetRegistryTests, RegistersAndFindsNormalizedMetadataByHandle) {
        const ProjectPaths paths{m_TempRoot, "Assets"};
        AssetRegistry registry{paths};
        const AssetHandle handle{42};

        EXPECT_EQ(registry.Register(handle, fs::path{"Models"} / ".." / "Models" / "tree.GLB"),
                  AssetRegistrationResult::Registered);
        const AssetMetadata* metadata = registry.Find(handle);
        ASSERT_NE(metadata, nullptr);
        EXPECT_EQ(metadata->Handle, handle);
        EXPECT_EQ(metadata->Type, AssetFileType::Model);
        EXPECT_EQ(metadata->SourcePath, fs::path{"Models"} / "tree.GLB");
    }

    TEST_F(AssetRegistryTests, UnknownAndInvalidHandlesDoNotResolve) {
        const ProjectPaths paths{m_TempRoot, "Assets"};
        AssetRegistry registry{paths};

        EXPECT_EQ(registry.Find(AssetHandle{}), nullptr);
        EXPECT_EQ(registry.Find(AssetHandle{42}), nullptr);
        EXPECT_EQ(registry.Register(AssetHandle{}, "Models/tree.glb"),
                  AssetRegistrationResult::InvalidAsset);
        EXPECT_EQ(registry.Find(AssetHandle{}), nullptr);
    }

    TEST_F(AssetRegistryTests, DuplicateHandleDoesNotReplaceItsOriginalMetadata) {
        const ProjectPaths paths{m_TempRoot, "Assets"};
        AssetRegistry registry{paths};
        const AssetHandle handle{42};

        ASSERT_EQ(registry.Register(handle, "Models/tree.glb"),
                  AssetRegistrationResult::Registered);
        EXPECT_EQ(registry.Register(handle, "Models/other.obj"),
                  AssetRegistrationResult::HandleConflict);
        ASSERT_NE(registry.Find(handle), nullptr);
        EXPECT_EQ(registry.Find(handle)->SourcePath, fs::path{"Models"} / "tree.glb");
    }

    TEST_F(AssetRegistryTests, DuplicateNormalizedPathDoesNotRegisterSecondHandle) {
        const ProjectPaths paths{m_TempRoot, "Assets"};
        AssetRegistry registry{paths};

        ASSERT_EQ(registry.Register(AssetHandle{42}, "Models/tree.glb"),
                  AssetRegistrationResult::Registered);
        EXPECT_EQ(
            registry.Register(AssetHandle{43}, fs::path{"Models"} / ".." / "Models" / "tree.glb"),
            AssetRegistrationResult::PathConflict);
        EXPECT_EQ(registry.Find(AssetHandle{43}), nullptr);
    }

    TEST_F(AssetRegistryTests, SameFileWithDifferentPathCaseIsAConflict) {
        const fs::path original = m_TempRoot / "Assets" / "Models" / "Tree.GLB";
        const fs::path alternate = m_TempRoot / "Assets" / "Models" / "tree.glb";
        std::ofstream file{original};
        ASSERT_TRUE(file.is_open());
        file.close();

        std::error_code error;
        const bool sameFile = fs::equivalent(original, alternate, error);
        if (error || !sameFile)
            GTEST_SKIP() << "Filesystem treats these paths as distinct";

        const ProjectPaths paths{m_TempRoot, "Assets"};
        AssetRegistry registry{paths};
        ASSERT_EQ(registry.Register(AssetHandle{42}, "Models/Tree.GLB"),
                  AssetRegistrationResult::Registered);
        EXPECT_EQ(registry.Register(AssetHandle{43}, "Models/tree.glb"),
                  AssetRegistrationResult::PathConflict);
        EXPECT_EQ(registry.Find(AssetHandle{43}), nullptr);
    }

    TEST_F(AssetRegistryTests, MissingPathsDifferingOnlyByAsciiCaseAreAConflict) {
        const ProjectPaths paths{m_TempRoot, "Assets"};
        AssetRegistry registry{paths};

        ASSERT_EQ(registry.Register(AssetHandle{44}, "Models/NotYet.GLB"),
                  AssetRegistrationResult::Registered);
        EXPECT_EQ(registry.Register(AssetHandle{45}, "Models/notyet.glb"),
                  AssetRegistrationResult::PathConflict);
        EXPECT_EQ(registry.Find(AssetHandle{45}), nullptr);
    }

    TEST_F(AssetRegistryTests, MissingSourceRetainsItsIdentityAndPath) {
        const ProjectPaths paths{m_TempRoot, "Assets"};
        AssetRegistry registry{paths};
        const AssetHandle handle{42};
        ASSERT_FALSE(fs::exists(m_TempRoot / "Assets" / "Missing" / "tree.obj"));

        EXPECT_EQ(registry.Register(handle, "Missing/tree.obj"),
                  AssetRegistrationResult::Registered);
        const AssetMetadata* metadata = registry.Find(handle);
        ASSERT_NE(metadata, nullptr);
        EXPECT_EQ(metadata->SourcePath, fs::path{"Missing"} / "tree.obj");
        EXPECT_EQ(metadata->Type, AssetFileType::Model);
    }

    TEST_F(AssetRegistryTests, InvalidSourceDoesNotRegisterHandle) {
        const ProjectPaths paths{m_TempRoot, "Assets"};
        AssetRegistry registry{paths};
        const AssetHandle handle{42};

        EXPECT_EQ(registry.Register(handle, "../outside.glb"),
                  AssetRegistrationResult::InvalidAsset);
        EXPECT_EQ(registry.Register(handle, "Models"), AssetRegistrationResult::InvalidAsset);
        EXPECT_EQ(registry.Find(handle), nullptr);
    }

    TEST_F(AssetRegistryTests, CheckSourceDistinguishesUnknownHandleFromMissingFile) {
        const ProjectPaths paths{m_TempRoot, "Assets"};
        AssetRegistry registry{paths};
        const AssetHandle handle{42};

        const AssetSourceCheck unknown = registry.CheckSource(handle);
        EXPECT_EQ(unknown.Metadata, nullptr);
        EXPECT_FALSE(unknown.Error);

        ASSERT_EQ(registry.Register(handle, "Models/missing.glb"),
                  AssetRegistrationResult::Registered);
        const AssetSourceCheck missing = registry.CheckSource(handle);
        ASSERT_NE(missing.Metadata, nullptr);
        EXPECT_EQ(missing.Metadata, registry.Find(handle));
        EXPECT_EQ(missing.Error, std::errc::no_such_file_or_directory);
    }

    TEST_F(AssetRegistryTests, CheckSourceReflectsFileCreationAndRemoval) {
        const ProjectPaths paths{m_TempRoot, "Assets"};
        AssetRegistry registry{paths};
        const AssetHandle handle{42};
        ASSERT_EQ(registry.Register(handle, "Models/tree.glb"),
                  AssetRegistrationResult::Registered);

        const fs::path source = m_TempRoot / "Assets" / "Models" / "tree.glb";
        EXPECT_EQ(registry.CheckSource(handle).Error, std::errc::no_such_file_or_directory);

        std::ofstream file{source};
        ASSERT_TRUE(file.is_open());
        file.close();
        const AssetSourceCheck present = registry.CheckSource(handle);
        EXPECT_EQ(present.Metadata, registry.Find(handle));
        EXPECT_FALSE(present.Error);

        ASSERT_TRUE(fs::remove(source));
        EXPECT_EQ(registry.CheckSource(handle).Error, std::errc::no_such_file_or_directory);
        EXPECT_NE(registry.Find(handle), nullptr);
    }

    TEST_F(AssetRegistryTests, CheckSourceReportsFileReplacedByDirectory) {
        const ProjectPaths paths{m_TempRoot, "Assets"};
        AssetRegistry registry{paths};
        const AssetHandle handle{42};
        ASSERT_EQ(registry.Register(handle, "Models/tree.glb"),
                  AssetRegistrationResult::Registered);
        ASSERT_TRUE(fs::create_directory(m_TempRoot / "Assets" / "Models" / "tree.glb"));

        const AssetSourceCheck status = registry.CheckSource(handle);
        ASSERT_NE(status.Metadata, nullptr);
        EXPECT_EQ(status.Error, std::errc::is_a_directory);
    }

    TEST_F(AssetRegistryTests, CheckSourceRejectsSymlinkThatNowEscapesAssetRoot) {
        const ProjectPaths paths{m_TempRoot, "Assets"};
        AssetRegistry registry{paths};
        const AssetHandle handle{42};
        ASSERT_EQ(registry.Register(handle, "Models/tree.glb"),
                  AssetRegistrationResult::Registered);

        const fs::path outside = m_TempRoot / "outside.glb";
        std::ofstream file{outside};
        ASSERT_TRUE(file.is_open());
        file.close();

        std::error_code error;
        fs::create_symlink(outside, m_TempRoot / "Assets" / "Models" / "tree.glb", error);
        if (error)
            GTEST_SKIP() << "File symlink unavailable: " << error.message();

        const AssetSourceCheck status = registry.CheckSource(handle);
        ASSERT_NE(status.Metadata, nullptr);
        EXPECT_EQ(status.Error, std::errc::permission_denied);
    }
}
