#include <chrono>
#include <filesystem>
#include <gtest/gtest.h>
#include <string>
#include <system_error>

#include "ProjectLight/Assets/AssetFileType.h"
#include "ProjectLight/Assets/AssetMetadata.h"
#include "ProjectLight/Assets/ProjectPath.h"

namespace ProjectLight
{
    namespace
    {
        namespace fs = std::filesystem;

        class AssetMetadataTests : public testing::Test
        {
        protected:
            void SetUp() override {
                const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
                m_TempRoot = fs::path{testing::TempDir()} /
                             ("ProjectLight_AssetMetadataTests_" + std::to_string(stamp));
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

    TEST(AssetFileTypeTests, RecognizesSupportedExtensions) {
        EXPECT_EQ(ClassifyAssetFile("picture.png"), AssetFileType::Image);
        EXPECT_EQ(ClassifyAssetFile("picture.jpg"), AssetFileType::Image);
        EXPECT_EQ(ClassifyAssetFile("picture.jpeg"), AssetFileType::Image);
        EXPECT_EQ(ClassifyAssetFile("mesh.obj"), AssetFileType::Model);
        EXPECT_EQ(ClassifyAssetFile("mesh.gltf"), AssetFileType::Model);
        EXPECT_EQ(ClassifyAssetFile("mesh.glb"), AssetFileType::Model);
        EXPECT_EQ(ClassifyAssetFile("lighting.vert"), AssetFileType::Shader);
        EXPECT_EQ(ClassifyAssetFile("lighting.frag"), AssetFileType::Shader);
        EXPECT_EQ(ClassifyAssetFile("common.glsl"), AssetFileType::Shader);
    }

    TEST(AssetFileTypeTests, MatchesExtensionsRegardlessOfAsciiCase) {
        EXPECT_EQ(ClassifyAssetFile("TEXTURE.PNG"), AssetFileType::Image);
        EXPECT_EQ(ClassifyAssetFile("Mesh.GlTf"), AssetFileType::Model);
        EXPECT_EQ(ClassifyAssetFile("Shader.FRAG"), AssetFileType::Shader);
    }

    TEST(AssetFileTypeTests, UsesOnlyTheFinalExtension) {
        EXPECT_EQ(ClassifyAssetFile(std::filesystem::path{"Assets"} / "mesh.backup.obj"),
                  AssetFileType::Model);
        EXPECT_EQ(ClassifyAssetFile("mesh.obj.backup"), AssetFileType::Unknown);
    }

    TEST(AssetFileTypeTests, UnknownAndExtensionlessFilesHaveFallbackType) {
        EXPECT_EQ(ClassifyAssetFile("notes.txt"), AssetFileType::Unknown);
        EXPECT_EQ(ClassifyAssetFile("README"), AssetFileType::Unknown);
        EXPECT_EQ(ClassifyAssetFile(std::filesystem::path{}), AssetFileType::Unknown);
    }

    TEST_F(AssetMetadataTests, KeepsHandleAndClassifiesNormalizedProjectPath) {
        const ProjectPaths paths{m_TempRoot, "Assets"};
        const AssetHandle handle{42};

        const auto metadata =
            MakeAssetMetadata(paths, handle, fs::path{"Models"} / ".." / "Models" / "tree.GLB");

        ASSERT_TRUE(metadata);
        EXPECT_EQ(metadata->Handle, handle);
        EXPECT_EQ(metadata->Type, AssetFileType::Model);
        EXPECT_EQ(metadata->SourcePath, fs::path{"Models"} / "tree.GLB");
    }

    TEST_F(AssetMetadataTests, RetainsIdentityForMissingOrUnknownFiles) {
        const ProjectPaths paths{m_TempRoot, "Assets"};
        const AssetHandle handle{314};

        const auto metadata = MakeAssetMetadata(paths, handle, "Missing/notes.txt");

        ASSERT_TRUE(metadata);
        EXPECT_EQ(metadata->Handle, handle);
        EXPECT_EQ(metadata->Type, AssetFileType::Unknown);
        EXPECT_EQ(metadata->SourcePath, fs::path{"Missing"} / "notes.txt");
    }

    TEST_F(AssetMetadataTests, RejectsInvalidHandlesAndPathsOutsideTheAssetRoot) {
        const ProjectPaths paths{m_TempRoot, "Assets"};
        const AssetHandle handle{7};

        EXPECT_FALSE(MakeAssetMetadata(paths, AssetHandle{}, "Models/tree.glb"));
        EXPECT_FALSE(MakeAssetMetadata(paths, handle, fs::path{}));
        EXPECT_FALSE(MakeAssetMetadata(paths, handle, "."));
        EXPECT_FALSE(MakeAssetMetadata(paths, handle, "../outside.glb"));
        EXPECT_FALSE(MakeAssetMetadata(paths, handle, m_TempRoot / "Assets" / "tree.glb"));
    }

    TEST_F(AssetMetadataTests, RejectsDirectoriesAsAssetFiles) {
        const ProjectPaths paths{m_TempRoot, "Assets"};

        EXPECT_FALSE(MakeAssetMetadata(paths, AssetHandle{7}, "Models"));
    }
}
