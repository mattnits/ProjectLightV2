#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <glm/vec3.hpp>
#include <gtest/gtest.h>
#include <limits>
#include <memory>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <system_error>

#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#endif

#include "ProjectLight/Core/UUID.h"
#include "ProjectLight/Scene/Components/MeshRendererComponent.h"
#include "ProjectLight/Scene/Scene.h"
#include "ProjectLight/Scene/SceneSerializer.h"

namespace ProjectLight
{
    namespace
    {
        namespace fs = std::filesystem;

        class SceneSerializerTests : public testing::Test
        {
        protected:
            void SetUp() override {
                const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
                m_TempRoot = fs::path{testing::TempDir()} /
                             ("ProjectLight_SceneSerializerTests_" + std::to_string(stamp));
                m_OwnsTempRoot = fs::create_directory(m_TempRoot);
                ASSERT_TRUE(m_OwnsTempRoot);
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

        private:
            bool m_OwnsTempRoot = false;
        };

        bool WriteDocument(const fs::path& path, const nlohmann::json& document) {
            std::ofstream output{path, std::ios::binary | std::ios::trunc};
            if (!output) {
                return false;
            }
            output << document.dump();
            output.close();
            return static_cast<bool>(output);
        }
    }

    TEST_F(SceneSerializerTests, SavesEmptySceneWithVersionAndClearsPreviousError) {
        const Scene scene;
        const fs::path sceneFile = m_TempRoot / "empty.plscene";
        std::string error = "stale error";

        ASSERT_TRUE(SceneSerializer::Save(scene, sceneFile, error)) << error;
        EXPECT_TRUE(error.empty());

        std::ifstream input{sceneFile, std::ios::binary};
        ASSERT_TRUE(input.is_open());
        const nlohmann::json document = nlohmann::json::parse(input);
        EXPECT_EQ(document.at("version"), 1);
        ASSERT_TRUE(document.at("entities").is_array());
        EXPECT_TRUE(document.at("entities").empty());
    }

    TEST_F(SceneSerializerTests, SavesEntitiesInPersistentIDOrderWithHierarchyAndTransform) {
        constexpr std::uint64_t rootID = 9007199254740993ULL;
        constexpr std::uint64_t childID = 9007199254740995ULL;
        Scene scene;
        const Entity child = scene.CreateEntityWithUUID(UUID{childID}, "Child \"quoted\"");
        const Entity root = scene.CreateEntityWithUUID(UUID{rootID}, "Root");
        auto& transform = scene.GetEntityTransform(child);
        transform.Translation = {1.5F, 2.0F, 3.25F};
        transform.Rotation = {10.0F, 20.0F, 30.0F};
        transform.Scale = {1.0F, 2.0F, 3.0F};
        ASSERT_TRUE(scene.SetParent(child, root));

        const fs::path sceneFile = m_TempRoot / "hierarchy.plscene";
        std::string error;
        ASSERT_TRUE(SceneSerializer::Save(scene, sceneFile, error)) << error;

        std::ifstream input{sceneFile, std::ios::binary};
        ASSERT_TRUE(input.is_open());
        const nlohmann::json document = nlohmann::json::parse(input);
        const auto& entities = document.at("entities");
        ASSERT_TRUE(entities.is_array());
        ASSERT_EQ(entities.size(), 2U);
        EXPECT_EQ(entities.at(0).at("id"), std::to_string(rootID));
        EXPECT_EQ(entities.at(0).at("name"), "Root");
        EXPECT_TRUE(entities.at(0).at("parent").is_null());
        EXPECT_EQ(entities.at(1).at("id"), std::to_string(childID));
        EXPECT_EQ(entities.at(1).at("name"), "Child \"quoted\"");
        EXPECT_EQ(entities.at(1).at("parent"), std::to_string(rootID));
        EXPECT_EQ(entities.at(1).at("transform").at("translation"),
                  nlohmann::json::array({1.5, 2.0, 3.25}));
        EXPECT_EQ(entities.at(1).at("transform").at("rotationDegrees"),
                  nlohmann::json::array({10.0, 20.0, 30.0}));
        EXPECT_EQ(entities.at(1).at("transform").at("scale"),
                  nlohmann::json::array({1.0, 2.0, 3.0}));
    }

    TEST_F(SceneSerializerTests, SavesAndLoadsMeshRendererAssetHandleAndVisibility) {
        constexpr std::uint64_t meshHandle = 9007199254740997ULL;
        Scene source;
        const Entity meshEntity = source.CreateEntityWithUUID(UUID{10}, "Mesh entity");
        static_cast<void>(source.CreateEntityWithUUID(UUID{11}, "Plain entity"));
        auto& renderer = source.AddComponent<MeshRendererComponent>(meshEntity);
        renderer.MeshAsset = AssetHandle{meshHandle};
        renderer.IsVisible = false;

        const fs::path sceneFile = m_TempRoot / "mesh-roundtrip.plscene";
        std::string error;
        ASSERT_TRUE(SceneSerializer::Save(source, sceneFile, error)) << error;
        EXPECT_TRUE(error.empty());

        std::ifstream input{sceneFile, std::ios::binary};
        ASSERT_TRUE(input.is_open());
        const nlohmann::json document = nlohmann::json::parse(input);
        EXPECT_EQ(document["entities"][0]["meshRenderer"]["meshAsset"], std::to_string(meshHandle));
        EXPECT_EQ(document["entities"][0]["meshRenderer"]["visible"], false);
        EXPECT_FALSE(document["entities"][1].contains("meshRenderer"));

        std::unique_ptr<Scene> loaded = SceneSerializer::Load(sceneFile, error);
        ASSERT_NE(loaded, nullptr) << error;
        const Entity restoredEntity = loaded->FindEntityByUUID(UUID{10});
        ASSERT_TRUE(restoredEntity.IsValid());
        ASSERT_TRUE(loaded->HasComponent<MeshRendererComponent>(restoredEntity));
        const auto& restoredRenderer = loaded->GetComponent<MeshRendererComponent>(restoredEntity);
        EXPECT_EQ(restoredRenderer.MeshAsset.GetValue(), meshHandle);
        EXPECT_EQ(restoredRenderer.MeshResource, nullptr);
        EXPECT_FALSE(restoredRenderer.IsVisible);
    }

    TEST_F(SceneSerializerTests, ReportsOpenFailureWithoutCreatingParentDirectory) {
        const Scene scene;
        const fs::path sceneFile = m_TempRoot / "Missing" / "scene.plscene";
        std::string error;

        EXPECT_FALSE(SceneSerializer::Save(scene, sceneFile, error));
        EXPECT_NE(error.find("Could not open temporary scene file"), std::string::npos);
        EXPECT_FALSE(fs::exists(sceneFile.parent_path()));
    }

    TEST_F(SceneSerializerTests, ReplacesExistingSceneAndRemovesTemporaryFile) {
        Scene scene;
        const Entity entity = scene.CreateEntityWithUUID(UUID{42}, "Before");
        const fs::path sceneFile = m_TempRoot / "existing.plscene";
        std::string error;
        ASSERT_TRUE(SceneSerializer::Save(scene, sceneFile, error)) << error;

        scene.SetEntityName(entity, "After");
        scene.GetEntityTransform(entity).Translation = {1.0F, 2.0F, 3.0F};
        ASSERT_TRUE(SceneSerializer::Save(scene, sceneFile, error)) << error;
        EXPECT_TRUE(error.empty());

        std::unique_ptr<Scene> loaded = SceneSerializer::Load(sceneFile, error);
        ASSERT_NE(loaded, nullptr) << error;
        const Entity restored = loaded->FindEntityByUUID(UUID{42});
        ASSERT_TRUE(restored.IsValid());
        EXPECT_EQ(loaded->GetEntityName(restored), "After");
        EXPECT_EQ(loaded->GetEntityTransform(restored).Translation, (glm::vec3{1.0F, 2.0F, 3.0F}));

        std::size_t fileCount = 0;
        for (const auto& entry : fs::directory_iterator{m_TempRoot}) {
            ++fileCount;
            EXPECT_EQ(entry.path(), sceneFile);
        }
        EXPECT_EQ(fileCount, 1U);
    }

    TEST_F(SceneSerializerTests, FailedPublishPreservesExistingSceneAndRemovesTemporaryFile) {
#ifdef _WIN32
        Scene scene;
        const Entity entity = scene.CreateEntityWithUUID(UUID{42}, "Before");
        const fs::path sceneFile = m_TempRoot / "existing.plscene";
        std::string error;
        ASSERT_TRUE(SceneSerializer::Save(scene, sceneFile, error)) << error;

        scene.SetEntityName(entity, "After");
        const HANDLE lockedFile =
            CreateFileW(sceneFile.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                        FILE_ATTRIBUTE_NORMAL, nullptr);
        ASSERT_NE(lockedFile, INVALID_HANDLE_VALUE) << GetLastError();

        const bool saved = SceneSerializer::Save(scene, sceneFile, error);
        ASSERT_NE(CloseHandle(lockedFile), 0);

        EXPECT_FALSE(saved);
        EXPECT_NE(error.find("Could not replace scene file"), std::string::npos);
        EXPECT_NE(error.find(sceneFile.string()), std::string::npos);

        std::unique_ptr<Scene> loaded = SceneSerializer::Load(sceneFile, error);
        ASSERT_NE(loaded, nullptr) << error;
        const Entity restored = loaded->FindEntityByUUID(UUID{42});
        ASSERT_TRUE(restored.IsValid());
        EXPECT_EQ(loaded->GetEntityName(restored), "Before");

        std::size_t fileCount = 0;
        for (const auto& entry : fs::directory_iterator{m_TempRoot}) {
            ++fileCount;
            EXPECT_EQ(entry.path(), sceneFile);
        }
        EXPECT_EQ(fileCount, 1U);
#else
        GTEST_SKIP() << "Windows file-sharing test";
#endif
    }

    TEST_F(SceneSerializerTests, RejectsNonFiniteTransformWithoutReplacingExistingFile) {
        Scene scene;
        const Entity entity = scene.CreateEntity("Invalid transform");
        scene.GetEntityTransform(entity).Rotation.y = std::numeric_limits<float>::quiet_NaN();

        const fs::path sceneFile = m_TempRoot / "existing.plscene";
        std::ofstream original{sceneFile, std::ios::binary};
        ASSERT_TRUE(original.is_open());
        original << "original content";
        original.close();

        std::string error;
        EXPECT_FALSE(SceneSerializer::Save(scene, sceneFile, error));
        EXPECT_NE(error.find("non-finite"), std::string::npos);
        EXPECT_NE(error.find(sceneFile.string()), std::string::npos);
        EXPECT_NE(error.find(std::to_string(scene.GetEntityUUID(entity).GetValue())),
                  std::string::npos);
        EXPECT_NE(error.find("transform.rotationDegrees"), std::string::npos);

        std::ifstream unchanged{sceneFile, std::ios::binary};
        ASSERT_TRUE(unchanged.is_open());
        std::string contents;
        std::getline(unchanged, contents);
        EXPECT_EQ(contents, "original content");
    }

    TEST_F(SceneSerializerTests, RejectsMeshRendererWithoutReplacingExistingFile) {
        Scene scene;
        const Entity entity = scene.CreateEntity("Mesh entity");
        static_cast<void>(scene.AddComponent<MeshRendererComponent>(entity));

        const fs::path sceneFile = m_TempRoot / "existing.plscene";
        std::ofstream original{sceneFile, std::ios::binary};
        ASSERT_TRUE(original.is_open());
        original << "original content";
        original.close();

        std::string error;
        EXPECT_FALSE(SceneSerializer::Save(scene, sceneFile, error));
        EXPECT_NE(error.find(sceneFile.string()), std::string::npos);
        EXPECT_NE(error.find(std::to_string(scene.GetEntityUUID(entity).GetValue())),
                  std::string::npos);
        EXPECT_NE(error.find("meshRenderer.meshAsset"), std::string::npos);

        std::ifstream unchanged{sceneFile, std::ios::binary};
        ASSERT_TRUE(unchanged.is_open());
        std::string contents;
        std::getline(unchanged, contents);
        EXPECT_EQ(contents, "original content");
    }

    TEST_F(SceneSerializerTests, LoadsEmptySceneAndClearsPreviousError) {
        const Scene source;
        const fs::path sceneFile = m_TempRoot / "empty.plscene";
        std::string error;
        ASSERT_TRUE(SceneSerializer::Save(source, sceneFile, error)) << error;

        error = "stale error";
        std::unique_ptr<Scene> loaded = SceneSerializer::Load(sceneFile, error);
        ASSERT_NE(loaded, nullptr) << error;
        EXPECT_TRUE(error.empty());

        int entityCount = 0;
        loaded->ForEachEntityData([&](UUID, const std::string&, const TransformComponent&,
                                      std::optional<UUID>,
                                      const MeshRendererComponent*) { ++entityCount; });
        EXPECT_EQ(entityCount, 0);
    }

    TEST_F(SceneSerializerTests, LoadReportsMissingFile) {
        const fs::path sceneFile = m_TempRoot / "missing.plscene";
        std::string error;

        EXPECT_EQ(SceneSerializer::Load(sceneFile, error), nullptr);
        EXPECT_NE(error.find("Could not open scene file"), std::string::npos);
    }

    TEST_F(SceneSerializerTests, LoadRejectsMalformedJsonAndUnsupportedVersion) {
        const fs::path sceneFile = m_TempRoot / "invalid.plscene";
        std::ofstream malformed{sceneFile, std::ios::binary};
        ASSERT_TRUE(malformed.is_open());
        malformed << "{ invalid";
        malformed.close();

        std::string error;
        EXPECT_EQ(SceneSerializer::Load(sceneFile, error), nullptr);
        EXPECT_NE(error.find("Could not load scene"), std::string::npos);
        EXPECT_NE(error.find(sceneFile.string()), std::string::npos);

        std::ofstream futureVersion{sceneFile, std::ios::binary | std::ios::trunc};
        ASSERT_TRUE(futureVersion.is_open());
        futureVersion << R"({"version":2,"entities":[]})";
        futureVersion.close();

        EXPECT_EQ(SceneSerializer::Load(sceneFile, error), nullptr);
        EXPECT_EQ(error, "Scene '" + sceneFile.string() +
                             "': unsupported scene version 2 (supported version: 1)");
    }

    TEST_F(SceneSerializerTests, LoadRejectsMissingAndNonIntegerVersions) {
        const fs::path sceneFile = m_TempRoot / "invalid-version.plscene";
        std::string error;

        ASSERT_TRUE(WriteDocument(sceneFile, {{"entities", nlohmann::json::array()}}));
        EXPECT_EQ(SceneSerializer::Load(sceneFile, error), nullptr);
        EXPECT_EQ(error, "Scene '" + sceneFile.string() + "': invalid scene version");

        for (const nlohmann::json& invalidVersion :
             {nlohmann::json("1"), nlohmann::json(1.5), nlohmann::json(true),
              nlohmann::json(nullptr)}) {
            ASSERT_TRUE(WriteDocument(
                sceneFile, {{"version", invalidVersion}, {"entities", nlohmann::json::array()}}));
            EXPECT_EQ(SceneSerializer::Load(sceneFile, error), nullptr);
            EXPECT_EQ(error, "Scene '" + sceneFile.string() + "': invalid scene version");
        }
    }

    TEST_F(SceneSerializerTests, LoadReportsUnsupportedOlderVersionWithoutChangingFile) {
        const fs::path sceneFile = m_TempRoot / "older-version.plscene";
        const nlohmann::json document = {{"version", 0}, {"entities", nlohmann::json::array()}};
        ASSERT_TRUE(WriteDocument(sceneFile, document));
        std::string error;

        EXPECT_EQ(SceneSerializer::Load(sceneFile, error), nullptr);
        EXPECT_EQ(error, "Scene '" + sceneFile.string() +
                             "': unsupported scene version 0 (supported version: 1)");

        std::ifstream input{sceneFile, std::ios::binary};
        ASSERT_TRUE(input.is_open());
        EXPECT_EQ(nlohmann::json::parse(input), document);
    }

    TEST_F(SceneSerializerTests, LoadRejectsInvalidEntityRecord) {
        const fs::path sceneFile = m_TempRoot / "entities.plscene";
        std::ofstream output{sceneFile, std::ios::binary};
        ASSERT_TRUE(output.is_open());
        output << R"({"version":1,"entities":[{}]})";
        output.close();

        std::string error;
        EXPECT_EQ(SceneSerializer::Load(sceneFile, error), nullptr);
        EXPECT_EQ(error,
                  "Could not load scene '" + sceneFile.string() + "': entities[0] is missing id");
    }

    TEST_F(SceneSerializerTests, LoadNamesMissingAndInvalidEntitiesArray) {
        const fs::path sceneFile = m_TempRoot / "invalid-root.plscene";
        std::string error;

        ASSERT_TRUE(WriteDocument(sceneFile, {{"version", 1}}));
        EXPECT_EQ(SceneSerializer::Load(sceneFile, error), nullptr);
        EXPECT_EQ(error, "Scene '" + sceneFile.string() + "': is missing entities");

        ASSERT_TRUE(WriteDocument(sceneFile, {{"version", 1}, {"entities", "not an array"}}));
        EXPECT_EQ(SceneSerializer::Load(sceneFile, error), nullptr);
        EXPECT_EQ(error, "Scene '" + sceneFile.string() + "': entities must be an array");
    }

    TEST_F(SceneSerializerTests, RoundTripsPersistentIDsTransformsAndForwardParentReference) {
        constexpr std::uint64_t childID = 9007199254740993ULL;
        constexpr std::uint64_t rootID = 9007199254740995ULL;
        Scene source;
        const Entity child = source.CreateEntityWithUUID(UUID{childID}, "Child \"quoted\"");
        const Entity root = source.CreateEntityWithUUID(UUID{rootID}, "Root");
        auto& transform = source.GetEntityTransform(child);
        transform.Translation = {1.5F, 2.0F, 3.25F};
        transform.Rotation = {10.0F, 20.0F, 30.0F};
        transform.Scale = {1.0F, 2.0F, 3.0F};
        ASSERT_TRUE(source.SetParent(child, root));

        const fs::path sceneFile = m_TempRoot / "roundtrip.plscene";
        std::string error;
        ASSERT_TRUE(SceneSerializer::Save(source, sceneFile, error)) << error;
        std::unique_ptr<Scene> loaded = SceneSerializer::Load(sceneFile, error);
        ASSERT_NE(loaded, nullptr) << error;
        EXPECT_TRUE(error.empty());

        const Entity loadedChild = loaded->FindEntityByUUID(UUID{childID});
        const Entity loadedRoot = loaded->FindEntityByUUID(UUID{rootID});
        ASSERT_TRUE(loadedChild.IsValid());
        ASSERT_TRUE(loadedRoot.IsValid());
        EXPECT_EQ(loaded->GetEntityName(loadedChild), "Child \"quoted\"");
        EXPECT_EQ(loaded->GetEntityName(loadedRoot), "Root");
        EXPECT_EQ(loaded->GetParent(loadedChild), loadedRoot);
        EXPECT_FALSE(loaded->GetParent(loadedRoot).IsValid());

        const auto& restored = loaded->GetEntityTransform(loadedChild);
        EXPECT_EQ(restored.Translation, transform.Translation);
        EXPECT_EQ(restored.Rotation, transform.Rotation);
        EXPECT_EQ(restored.Scale, transform.Scale);
    }

    TEST_F(SceneSerializerTests, RepresentativeSceneIsEquivalentAfterSaveLoadSave) {
        Scene source;
        const Entity grandchild =
            source.CreateEntityWithUUID(UUID{9007199254740997ULL}, "Grandchild");
        const Entity child = source.CreateEntityWithUUID(UUID{9007199254740995ULL}, "Child");
        const Entity root = source.CreateEntityWithUUID(UUID{9007199254740993ULL}, "Root");
        static_cast<void>(source.CreateEntityWithUUID(UUID{9007199254740999ULL}, "Other root"));
        ASSERT_TRUE(source.SetParent(child, root));
        ASSERT_TRUE(source.SetParent(grandchild, child));

        auto& childTransform = source.GetEntityTransform(child);
        childTransform.Translation = {1.25F, -2.0F, 3.5F};
        childTransform.Rotation = {15.0F, 30.0F, -45.0F};
        childTransform.Scale = {2.0F, 1.5F, 0.5F};
        source.GetEntityTransform(grandchild).Translation = {-1.0F, 4.0F, 2.0F};

        auto& renderer = source.AddComponent<MeshRendererComponent>(grandchild);
        renderer.MeshAsset = AssetHandle{9007199254740991ULL};
        renderer.IsVisible = false;

        const fs::path firstFile = m_TempRoot / "first.plscene";
        const fs::path secondFile = m_TempRoot / "second.plscene";
        std::string error;
        ASSERT_TRUE(SceneSerializer::Save(source, firstFile, error)) << error;
        std::unique_ptr<Scene> loaded = SceneSerializer::Load(firstFile, error);
        ASSERT_NE(loaded, nullptr) << error;
        ASSERT_TRUE(SceneSerializer::Save(*loaded, secondFile, error)) << error;

        std::ifstream firstInput{firstFile, std::ios::binary};
        std::ifstream secondInput{secondFile, std::ios::binary};
        ASSERT_TRUE(firstInput.is_open());
        ASSERT_TRUE(secondInput.is_open());
        const nlohmann::json firstDocument = nlohmann::json::parse(firstInput);
        const nlohmann::json secondDocument = nlohmann::json::parse(secondInput);
        ASSERT_EQ(firstDocument.at("entities").size(), 4U);
        EXPECT_EQ(secondDocument, firstDocument);
    }

    TEST_F(SceneSerializerTests, LoadRestoresMeshRendererAssetHandleAndVisibility) {
        constexpr std::uint64_t meshHandle = 9007199254740997ULL;
        Scene source;
        static_cast<void>(source.CreateEntityWithUUID(UUID{10}, "Mesh entity"));
        static_cast<void>(source.CreateEntityWithUUID(UUID{11}, "Plain entity"));
        const fs::path sceneFile = m_TempRoot / "mesh-reference.plscene";
        std::string error;
        ASSERT_TRUE(SceneSerializer::Save(source, sceneFile, error)) << error;

        std::ifstream input{sceneFile, std::ios::binary};
        ASSERT_TRUE(input.is_open());
        nlohmann::json document = nlohmann::json::parse(input);
        input.close();
        document["entities"][0]["meshRenderer"] = {{"meshAsset", std::to_string(meshHandle)},
                                                   {"visible", false}};
        ASSERT_TRUE(WriteDocument(sceneFile, document));

        std::unique_ptr<Scene> loaded = SceneSerializer::Load(sceneFile, error);
        ASSERT_NE(loaded, nullptr) << error;
        EXPECT_TRUE(error.empty());
        const Entity meshEntity = loaded->FindEntityByUUID(UUID{10});
        const Entity plainEntity = loaded->FindEntityByUUID(UUID{11});
        ASSERT_TRUE(meshEntity.IsValid());
        ASSERT_TRUE(plainEntity.IsValid());
        ASSERT_TRUE(loaded->HasComponent<MeshRendererComponent>(meshEntity));
        EXPECT_FALSE(loaded->HasComponent<MeshRendererComponent>(plainEntity));
        const auto& renderer = loaded->GetComponent<MeshRendererComponent>(meshEntity);
        EXPECT_EQ(renderer.MeshAsset.GetValue(), meshHandle);
        EXPECT_EQ(renderer.MeshResource, nullptr);
        EXPECT_FALSE(renderer.IsVisible);
    }

    TEST_F(SceneSerializerTests, LoadRejectsMalformedMeshRendererRecords) {
        Scene source;
        static_cast<void>(source.CreateEntityWithUUID(UUID{10}, "Mesh entity"));
        const fs::path sceneFile = m_TempRoot / "invalid-mesh-reference.plscene";
        std::string error;
        ASSERT_TRUE(SceneSerializer::Save(source, sceneFile, error)) << error;

        std::ifstream input{sceneFile, std::ios::binary};
        ASSERT_TRUE(input.is_open());
        const nlohmann::json baseDocument = nlohmann::json::parse(input);
        input.close();

        for (const nlohmann::json& invalidRenderer :
             {nlohmann::json{{"meshAsset", "0"}, {"visible", true}},
              nlohmann::json{{"meshAsset", 42}, {"visible", true}},
              nlohmann::json{{"meshAsset", "42"}},
              nlohmann::json{{"meshAsset", "42"}, {"visible", "yes"}}}) {
            nlohmann::json document = baseDocument;
            document["entities"][0]["meshRenderer"] = invalidRenderer;
            ASSERT_TRUE(WriteDocument(sceneFile, document));
            EXPECT_EQ(SceneSerializer::Load(sceneFile, error), nullptr);
            EXPECT_NE(error.find(sceneFile.string()), std::string::npos);
            EXPECT_NE(error.find("entities[0]"), std::string::npos);
            EXPECT_NE(error.find("meshRenderer"), std::string::npos);
        }
    }

    TEST_F(SceneSerializerTests, LoadRejectsUnknownFieldsThatWouldBeLostOnSave) {
        Scene source;
        static_cast<void>(source.CreateEntityWithUUID(UUID{10}, "Entity"));
        const fs::path sceneFile = m_TempRoot / "unknown-fields.plscene";
        std::string error;
        ASSERT_TRUE(SceneSerializer::Save(source, sceneFile, error)) << error;

        std::ifstream input{sceneFile, std::ios::binary};
        ASSERT_TRUE(input.is_open());
        const nlohmann::json baseDocument = nlohmann::json::parse(input);
        input.close();

        nlohmann::json document = baseDocument;
        document["unknownRootField"] = true;
        ASSERT_TRUE(WriteDocument(sceneFile, document));
        EXPECT_EQ(SceneSerializer::Load(sceneFile, error), nullptr);
        EXPECT_EQ(error, "Scene '" + sceneFile.string() + "': has an unsupported root field");

        document = baseDocument;
        document["entities"][0]["unknownComponent"] = true;
        ASSERT_TRUE(WriteDocument(sceneFile, document));
        EXPECT_EQ(SceneSerializer::Load(sceneFile, error), nullptr);
        EXPECT_NE(error.find(sceneFile.string()), std::string::npos);
        EXPECT_NE(error.find("entities[0] has an unsupported entity field"), std::string::npos);

        document = baseDocument;
        document["entities"][0]["transform"]["unknownField"] = true;
        ASSERT_TRUE(WriteDocument(sceneFile, document));
        EXPECT_EQ(SceneSerializer::Load(sceneFile, error), nullptr);
        EXPECT_NE(error.find(sceneFile.string()), std::string::npos);
        EXPECT_NE(error.find("entities[0] has an unsupported transform field"), std::string::npos);

        document = baseDocument;
        document["entities"][0]["meshRenderer"] = {
            {"meshAsset", "42"}, {"visible", true}, {"unknownField", true}};
        ASSERT_TRUE(WriteDocument(sceneFile, document));
        EXPECT_EQ(SceneSerializer::Load(sceneFile, error), nullptr);
        EXPECT_NE(error.find(sceneFile.string()), std::string::npos);
        EXPECT_NE(error.find("entities[0] has an unsupported meshRenderer field"),
                  std::string::npos);
    }

    TEST_F(SceneSerializerTests, LoadRejectsMissingAndCyclicParentReferences) {
        Scene source;
        const Entity first = source.CreateEntityWithUUID(UUID{1}, "First");
        const Entity second = source.CreateEntityWithUUID(UUID{2}, "Second");
        ASSERT_TRUE(source.SetParent(second, first));
        const fs::path sceneFile = m_TempRoot / "parents.plscene";
        std::string error;
        ASSERT_TRUE(SceneSerializer::Save(source, sceneFile, error)) << error;

        std::ifstream input{sceneFile, std::ios::binary};
        ASSERT_TRUE(input.is_open());
        nlohmann::json document = nlohmann::json::parse(input);
        input.close();

        document["entities"][1]["parent"] = "999";
        ASSERT_TRUE(WriteDocument(sceneFile, document));
        EXPECT_EQ(SceneSerializer::Load(sceneFile, error), nullptr);
        EXPECT_NE(error.find(sceneFile.string()), std::string::npos);
        EXPECT_NE(error.find("entity 2 references missing parent 999"), std::string::npos);

        document["entities"][0]["parent"] = "2";
        document["entities"][1]["parent"] = "1";
        ASSERT_TRUE(WriteDocument(sceneFile, document));
        EXPECT_EQ(SceneSerializer::Load(sceneFile, error), nullptr);
        EXPECT_NE(error.find(sceneFile.string()), std::string::npos);
        EXPECT_NE(error.find("cyclic parent relationship"), std::string::npos);
    }

    TEST_F(SceneSerializerTests, LoadRejectsDuplicateIDAndInvalidTransform) {
        Scene source;
        static_cast<void>(source.CreateEntityWithUUID(UUID{1}, "First"));
        static_cast<void>(source.CreateEntityWithUUID(UUID{2}, "Second"));
        const fs::path sceneFile = m_TempRoot / "invalid-records.plscene";
        std::string error;
        ASSERT_TRUE(SceneSerializer::Save(source, sceneFile, error)) << error;

        std::ifstream input{sceneFile, std::ios::binary};
        ASSERT_TRUE(input.is_open());
        nlohmann::json document = nlohmann::json::parse(input);
        input.close();

        document["entities"][1]["id"] = "1";
        ASSERT_TRUE(WriteDocument(sceneFile, document));
        EXPECT_EQ(SceneSerializer::Load(sceneFile, error), nullptr);
        EXPECT_NE(error.find("already exists"), std::string::npos);
        EXPECT_NE(error.find(sceneFile.string()), std::string::npos);
        EXPECT_NE(error.find("entities[1] (id 1)"), std::string::npos);

        document["entities"][1]["id"] = "2";
        document["entities"][1]["transform"]["scale"] = nlohmann::json::array({1, 2});
        ASSERT_TRUE(WriteDocument(sceneFile, document));
        EXPECT_EQ(SceneSerializer::Load(sceneFile, error), nullptr);
        EXPECT_NE(error.find(sceneFile.string()), std::string::npos);
        EXPECT_NE(error.find("entities[1] has invalid transform.scale"), std::string::npos);
    }
}
