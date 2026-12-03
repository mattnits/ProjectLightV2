#include <cstddef>
#include <cstdint>
#include <gtest/gtest.h>
#include <limits>
#include <vector>

#include "ProjectLight/Editor/Picking/EntityPickMap.h"
#include "ProjectLight/Scene/Scene.h"

namespace ProjectLight
{
    TEST(EntityPickMapTests, EmptyMapRejectsBackgroundAndOutOfRangeIDs) {
        Scene scene;
        EntityPickMap map;

        EXPECT_FALSE(map.Resolve(scene, EntityPickMap::NoEntityID).IsValid());
        EXPECT_FALSE(map.Resolve(scene, 1).IsValid());
        EXPECT_FALSE(map.Resolve(scene, std::numeric_limits<std::uint32_t>::max()).IsValid());
    }

    TEST(EntityPickMapTests, RegisteredIDsResolveCorrectEntitiesAfterStorageGrowthAndRename) {
        Scene scene;
        EntityPickMap map;
        std::vector<Entity> entities;
        std::vector<std::uint32_t> pickingIDs;

        for (int count = 0; count < 256; ++count) {
            const Entity entity = scene.CreateEntity("Same name");
            entities.push_back(entity);
            const std::uint32_t pickingID = map.Register(entity);
            EXPECT_EQ(pickingID, static_cast<std::uint32_t>(count + 1));
            pickingIDs.push_back(pickingID);
        }
        scene.SetEntityName(entities.front(), "Renamed");

        for (std::size_t index = 0; index < entities.size(); ++index) {
            EXPECT_EQ(map.Resolve(scene, pickingIDs[index]), entities[index]);
        }
        EXPECT_FALSE(map.Resolve(scene, EntityPickMap::NoEntityID).IsValid());
        EXPECT_FALSE(map.Resolve(scene, 257).IsValid());
        EXPECT_FALSE(map.Resolve(scene, std::numeric_limits<std::uint32_t>::max()).IsValid());
    }

    TEST(EntityPickMapTests, InvalidEntitiesDoNotConsumePickingIDs) {
        Scene scene;
        EntityPickMap map;
        const Entity destroyed = scene.CreateEntity();
        ASSERT_TRUE(scene.DestroyEntity(destroyed));

        EXPECT_EQ(map.Register(Entity{}), EntityPickMap::NoEntityID);
        EXPECT_EQ(map.Register(destroyed), EntityPickMap::NoEntityID);
        const Entity valid = scene.CreateEntity();
        const std::uint32_t pickingID = map.Register(valid);
        EXPECT_EQ(pickingID, 1);
        EXPECT_EQ(map.Resolve(scene, pickingID), valid);
    }

    TEST(EntityPickMapTests, ResolveRejectsForeignSceneWithMatchingRuntimeHandle) {
        Scene firstScene;
        Scene secondScene;
        EntityPickMap map;
        const Entity first = firstScene.CreateEntity();
        const Entity second = secondScene.CreateEntity();
        ASSERT_EQ(first.GetHandle(), second.GetHandle());
        const std::uint32_t firstID = map.Register(first);
        const std::uint32_t secondID = map.Register(second);

        EXPECT_EQ(map.Resolve(firstScene, firstID), first);
        EXPECT_FALSE(map.Resolve(secondScene, firstID).IsValid());
        EXPECT_EQ(map.Resolve(secondScene, secondID), second);
        EXPECT_FALSE(map.Resolve(firstScene, secondID).IsValid());
    }

    TEST(EntityPickMapTests, DeletedEntityIDCannotResolveToReplacementEntity) {
        Scene scene;
        EntityPickMap map;
        const Entity original = scene.CreateEntity();
        const std::uint32_t originalID = map.Register(original);
        ASSERT_TRUE(scene.DestroyEntity(original));
        const Entity replacement = scene.CreateEntity();

        EXPECT_FALSE(map.Resolve(scene, originalID).IsValid());
        const std::uint32_t replacementID = map.Register(replacement);
        EXPECT_NE(replacementID, originalID);
        EXPECT_EQ(map.Resolve(scene, replacementID), replacement);
        EXPECT_FALSE(map.Resolve(scene, originalID).IsValid());
    }

    TEST(EntityPickMapTests, DestroyingSubtreeInvalidatesItsIDsWithoutShiftingOtherMappings) {
        Scene scene;
        EntityPickMap map;
        const Entity parent = scene.CreateEntity();
        const Entity child = scene.CreateEntity();
        const Entity unrelated = scene.CreateEntity();
        ASSERT_TRUE(scene.SetParent(child, parent));
        const std::uint32_t parentID = map.Register(parent);
        const std::uint32_t childID = map.Register(child);
        const std::uint32_t unrelatedID = map.Register(unrelated);
        ASSERT_TRUE(scene.DestroyEntity(parent));

        EXPECT_FALSE(map.Resolve(scene, parentID).IsValid());
        EXPECT_FALSE(map.Resolve(scene, childID).IsValid());
        EXPECT_EQ(map.Resolve(scene, unrelatedID), unrelated);
    }

    TEST(EntityPickMapTests, ClearDropsPreviousMappingsAndRestartsIDsForNewImage) {
        Scene scene;
        EntityPickMap map;
        const Entity first = scene.CreateEntity();
        const Entity second = scene.CreateEntity();
        const std::uint32_t firstID = map.Register(first);
        const std::uint32_t secondID = map.Register(second);
        map.Clear();

        EXPECT_FALSE(map.Resolve(scene, firstID).IsValid());
        EXPECT_FALSE(map.Resolve(scene, secondID).IsValid());
        EXPECT_TRUE(scene.IsValid(first));
        EXPECT_TRUE(scene.IsValid(second));

        const std::uint32_t newID = map.Register(second);
        EXPECT_EQ(newID, 1);
        EXPECT_EQ(map.Resolve(scene, newID), second);
        EXPECT_FALSE(map.Resolve(scene, secondID).IsValid());
        map.Clear();
        map.Clear();
        EXPECT_FALSE(map.Resolve(scene, newID).IsValid());
    }
}
