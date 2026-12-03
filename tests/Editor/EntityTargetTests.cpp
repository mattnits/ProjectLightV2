#include <gtest/gtest.h>

#include "ProjectLight/Core/UUID.h"
#include "ProjectLight/Editor/History/EntityTarget.h"
#include "ProjectLight/Scene/Entity.h"
#include "ProjectLight/Scene/Scene.h"

namespace ProjectLight
{
    TEST(EntityTargetTests, DefaultNullOwnerAndZeroIDDoNotResolve) {
        Scene scene;
        const Entity entity = scene.CreateEntity();
        const EntityTarget empty;
        const EntityTarget noOwner{.ID = scene.GetEntityUUID(entity)};
        const EntityTarget zeroID{.Owner = &scene, .ID = UUID{0}};

        EXPECT_FALSE(empty.Resolve(scene).IsValid());
        EXPECT_FALSE(noOwner.Resolve(scene).IsValid());
        EXPECT_FALSE(zeroID.Resolve(scene).IsValid());
    }

    TEST(EntityTargetTests, ResolvesOwningSceneEntityAfterRename) {
        Scene scene;
        const Entity entity = scene.CreateEntity("Original");
        const EntityTarget target{.Owner = &scene, .ID = scene.GetEntityUUID(entity)};

        scene.SetEntityName(entity, "Renamed");

        EXPECT_EQ(target.Resolve(scene), entity);
        EXPECT_EQ(scene.GetEntityName(target.Resolve(scene)), "Renamed");
    }

    TEST(EntityTargetTests, RejectsOtherSceneEvenWhenUUIDAndRuntimeHandleMatch) {
        Scene firstScene;
        Scene secondScene;
        const UUID id;
        const Entity first = firstScene.CreateEntityWithUUID(id);
        const Entity second = secondScene.CreateEntityWithUUID(id);
        const EntityTarget target{.Owner = &firstScene, .ID = id};
        ASSERT_EQ(first.GetHandle(), second.GetHandle());

        EXPECT_EQ(target.Resolve(firstScene), first);
        EXPECT_FALSE(target.Resolve(secondScene).IsValid());
        EXPECT_EQ(secondScene.FindEntityByUUID(id), second);
    }

    TEST(EntityTargetTests, ResolvesRecreatedEntityWithoutRevivingOriginalWrapper) {
        Scene scene;
        const Entity original = scene.CreateEntity();
        const EntityTarget target{.Owner = &scene, .ID = scene.GetEntityUUID(original)};
        ASSERT_TRUE(scene.DestroyEntity(original));
        EXPECT_FALSE(target.Resolve(scene).IsValid());

        const Entity restored = scene.CreateEntityWithUUID(target.ID);

        EXPECT_EQ(target.Resolve(scene), restored);
        EXPECT_FALSE(original.IsValid());
        EXPECT_NE(restored.GetHandle(), original.GetHandle());
    }

    TEST(EntityTargetTests, DoesNotResolveUnrelatedReplacementWithRecycledHandle) {
        Scene scene;
        const Entity original = scene.CreateEntity();
        const EntityTarget target{.Owner = &scene, .ID = scene.GetEntityUUID(original)};
        ASSERT_TRUE(scene.DestroyEntity(original));
        const Entity replacement = scene.CreateEntity();

        EXPECT_FALSE(target.Resolve(scene).IsValid());
        EXPECT_TRUE(scene.IsValid(replacement));
        EXPECT_NE(scene.GetEntityUUID(replacement), target.ID);
    }
}
