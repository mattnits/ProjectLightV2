#include <filesystem>
#include <gtest/gtest.h>

#include "ProjectLight/Assets/AssetFileType.h"

namespace ProjectLight
{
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
}
