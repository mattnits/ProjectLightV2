#include <cstddef>
#include <glm/vec3.hpp>
#include <gtest/gtest.h>
#include <initializer_list>
#include <vector>

#include "ProjectLight/Core/UUID.h"
#include "ProjectLight/Editor/History/DuplicateEntityEdit.h"
#include "ProjectLight/Editor/History/EditHistory.h"
#include "ProjectLight/Editor/History/EntityTarget.h"
#include "ProjectLight/Editor/History/MeshVisibilityEdit.h"
#include "ProjectLight/Editor/History/NameEdit.h"
#include "ProjectLight/Editor/History/TransformEdit.h"
#include "ProjectLight/Scene/Components/MeshRendererComponent.h"
#include "ProjectLight/Scene/Components/TransformComponent.h"
#include "ProjectLight/Scene/Entity.h"
#include "ProjectLight/Scene/Scene.h"

namespace ProjectLight
{
    namespace
    {
        EntityTarget TargetFor(Scene& scene, Entity entity) {
            return {.Owner = &scene, .ID = scene.GetEntityUUID(entity)};
        }

        DuplicateEntityEdit Snapshot(Scene& scene, Entity entity) {
            DuplicateEntityEdit edit{
                .Target = TargetFor(scene, entity),
                .Name = scene.GetEntityName(entity),
                .Transform = scene.GetEntityTransform(entity),
            };
            if (scene.HasComponent<MeshRendererComponent>(entity)) {
                edit.MeshRenderer = scene.GetComponent<MeshRendererComponent>(entity);
            }
            return edit;
        }

        Entity DuplicateAndRecord(Scene& scene, EditHistory& history, Entity source) {
            const Entity duplicate = scene.DuplicateEntity(source);
            history.RecordAppliedEdit(Snapshot(scene, duplicate));
            return duplicate;
        }
    }

    TEST(DuplicateEntityEditTests, DuplicateEntityOperationCreatesOneUndoableCopy) {
        Scene scene;
        EditHistory history;
        const Entity source = scene.CreateEntity("Cube");
        scene.GetEntityTransform(source).Translation = {2.0F, 3.0F, 4.0F};
        scene.AddComponent<MeshRendererComponent>(source).IsVisible = false;

        const Entity duplicate = history.DuplicateEntity(scene, source);
        ASSERT_TRUE(scene.IsValid(duplicate));
        const UUID duplicateID = scene.GetEntityUUID(duplicate);
        EXPECT_NE(duplicateID, scene.GetEntityUUID(source));
        EXPECT_EQ(scene.GetEntityName(duplicate), "Cube Copy");
        EXPECT_EQ(scene.GetEntityTransform(duplicate).Translation, (glm::vec3{2.0F, 3.0F, 4.0F}));
        ASSERT_TRUE(scene.HasComponent<MeshRendererComponent>(duplicate));
        EXPECT_FALSE(scene.GetComponent<MeshRendererComponent>(duplicate).IsVisible);
        EXPECT_TRUE(history.CanUndo());
        EXPECT_FALSE(history.CanRedo());

        ASSERT_TRUE(history.Undo(scene));
        EXPECT_FALSE(scene.IsValid(duplicate));
        EXPECT_TRUE(scene.IsValid(source));
        EXPECT_FALSE(history.CanUndo());
        EXPECT_TRUE(history.CanRedo());

        ASSERT_TRUE(history.Redo(scene));
        const Entity restored = scene.FindEntityByUUID(duplicateID);
        ASSERT_TRUE(scene.IsValid(restored));
        EXPECT_FALSE(scene.IsValid(duplicate));
        EXPECT_EQ(scene.GetEntityName(restored), "Cube Copy");
        EXPECT_EQ(scene.GetEntityTransform(restored).Translation, (glm::vec3{2.0F, 3.0F, 4.0F}));
        ASSERT_TRUE(scene.HasComponent<MeshRendererComponent>(restored));
        EXPECT_FALSE(scene.GetComponent<MeshRendererComponent>(restored).IsVisible);
    }

    TEST(DuplicateEntityEditTests, DuplicateEntityOperationRejectsInvalidSourcesAndActiveEdits) {
        Scene scene;
        Scene foreignScene;
        EditHistory history;
        const Entity source = scene.CreateEntity("Source");
        const Entity foreign = foreignScene.CreateEntity("Foreign");

        EXPECT_FALSE(history.DuplicateEntity(scene, Entity{}).IsValid());
        EXPECT_FALSE(history.DuplicateEntity(scene, foreign).IsValid());
        ASSERT_TRUE(history.BeginEdit(scene, source, scene.GetEntityTransform(source)));
        EXPECT_FALSE(history.DuplicateEntity(scene, source).IsValid());
        ASSERT_TRUE(history.CancelEdit(scene));

        std::size_t rootCount = 0;
        scene.ForEachRootEntity([&](Entity) { ++rootCount; });
        EXPECT_EQ(rootCount, 1U);
        EXPECT_FALSE(history.CanUndo());
        EXPECT_FALSE(history.CanRedo());
        EXPECT_TRUE(scene.IsValid(source));
    }

    TEST(DuplicateEntityEditTests, EmptyEntityRoundTripsKeepUUIDAndLeaveSourceIntact) {
        Scene scene;
        EditHistory history;
        const Entity source = scene.CreateEntity("Empty");
        const Entity duplicate = DuplicateAndRecord(scene, history, source);
        const UUID id = scene.GetEntityUUID(duplicate);
        const UUID sourceID = scene.GetEntityUUID(source);

        for (int cycle = 0; cycle < 3; ++cycle) {
            ASSERT_TRUE(history.Undo(scene));
            EXPECT_FALSE(scene.FindEntityByUUID(id).IsValid());
            EXPECT_FALSE(duplicate.IsValid());
            EXPECT_FALSE(history.CanUndo());
            ASSERT_TRUE(history.Redo(scene));
            const Entity restored = scene.FindEntityByUUID(id);
            ASSERT_TRUE(scene.IsValid(restored));
            EXPECT_EQ(scene.GetEntityName(restored), "Empty Copy");
            EXPECT_FALSE(scene.HasComponent<MeshRendererComponent>(restored));
            EXPECT_FALSE(scene.GetParent(restored).IsValid());
            EXPECT_EQ(scene.GetChildCount(restored), 0);
            EXPECT_FALSE(history.CanRedo());
            EXPECT_TRUE(scene.IsValid(source));
            EXPECT_EQ(scene.GetEntityUUID(source), sourceID);
            EXPECT_EQ(scene.GetEntityName(source), "Empty");
        }
    }

    TEST(DuplicateEntityEditTests, SnapshotOwnsStateAndRedoDoesNotRequireSource) {
        Scene scene;
        EditHistory history;
        const Entity source = scene.CreateEntity("Original");
        scene.GetEntityTransform(source) = TransformComponent{
            .Translation = {1.0F, 2.0F, 3.0F},
            .Rotation = {10.0F, 20.0F, 30.0F},
            .Scale = {2.0F, 3.0F, 4.0F},
        };
        scene.AddComponent<MeshRendererComponent>(source).IsVisible = false;
        const Entity duplicate = scene.DuplicateEntity(source);
        DuplicateEntityEdit edit = Snapshot(scene, duplicate);
        const UUID id = edit.Target.ID;
        history.RecordAppliedEdit(edit);
        edit.Name = "Mutated snapshot";
        edit.Transform = TransformComponent{};
        edit.MeshRenderer.reset();
        ASSERT_TRUE(history.Undo(scene));
        ASSERT_TRUE(scene.DestroyEntity(source));

        ASSERT_TRUE(history.Redo(scene));

        const Entity restored = scene.FindEntityByUUID(id);
        ASSERT_TRUE(scene.IsValid(restored));
        EXPECT_EQ(scene.GetEntityName(restored), "Original Copy");
        EXPECT_EQ(scene.GetEntityTransform(restored).Translation, (glm::vec3{1.0F, 2.0F, 3.0F}));
        EXPECT_EQ(scene.GetEntityTransform(restored).Rotation, (glm::vec3{10.0F, 20.0F, 30.0F}));
        EXPECT_EQ(scene.GetEntityTransform(restored).Scale, (glm::vec3{2.0F, 3.0F, 4.0F}));
        ASSERT_TRUE(scene.HasComponent<MeshRendererComponent>(restored));
        EXPECT_FALSE(scene.GetComponent<MeshRendererComponent>(restored).IsVisible);
        EXPECT_FALSE(scene.GetComponent<MeshRendererComponent>(restored).MeshAsset.IsValid());
    }

    TEST(DuplicateEntityEditTests, MixedEditsRedoAgainstRecreatedDuplicateInOrder) {
        Scene scene;
        EditHistory history;
        const Entity source = scene.CreateEntity("Cube");
        static_cast<void>(scene.AddComponent<MeshRendererComponent>(source));
        const Entity duplicate = DuplicateAndRecord(scene, history, source);
        const EntityTarget target = TargetFor(scene, duplicate);
        const TransformComponent before = scene.GetEntityTransform(duplicate);
        scene.GetEntityTransform(duplicate).Translation.x = 12.0F;
        history.RecordAppliedEdit(
            TransformEdit{target, before, scene.GetEntityTransform(duplicate)});
        scene.SetEntityName(duplicate, "Edited");
        history.RecordAppliedEdit(NameEdit{target, "Cube Copy", "Edited"});
        scene.GetComponent<MeshRendererComponent>(duplicate).IsVisible = false;
        history.RecordAppliedEdit(MeshVisibilityEdit{target, true, false});

        ASSERT_TRUE(history.Undo(scene));
        EXPECT_TRUE(scene.GetComponent<MeshRendererComponent>(duplicate).IsVisible);
        ASSERT_TRUE(history.Undo(scene));
        EXPECT_EQ(scene.GetEntityName(duplicate), "Cube Copy");
        ASSERT_TRUE(history.Undo(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(duplicate).Translation.x, 0.0F);
        ASSERT_TRUE(history.Undo(scene));
        EXPECT_FALSE(target.Resolve(scene).IsValid());
        EXPECT_FALSE(history.CanUndo());

        ASSERT_TRUE(history.Redo(scene));
        const Entity restored = target.Resolve(scene);
        ASSERT_TRUE(scene.IsValid(restored));
        EXPECT_FALSE(duplicate.IsValid());
        EXPECT_EQ(scene.GetEntityName(restored), "Cube Copy");
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(restored).Translation.x, 0.0F);
        EXPECT_TRUE(scene.GetComponent<MeshRendererComponent>(restored).IsVisible);
        ASSERT_TRUE(history.Redo(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(restored).Translation.x, 12.0F);
        ASSERT_TRUE(history.Redo(scene));
        EXPECT_EQ(scene.GetEntityName(restored), "Edited");
        ASSERT_TRUE(history.Redo(scene));
        EXPECT_FALSE(scene.GetComponent<MeshRendererComponent>(restored).IsVisible);
        EXPECT_FALSE(history.CanRedo());
        EXPECT_TRUE(scene.IsValid(source));
    }

    TEST(DuplicateEntityEditTests, InvalidTargetsFailWithoutMovingHistory) {
        Scene scene;
        const Entity existing = scene.CreateEntity("Existing");
        const EntityTarget noOwner{.ID = scene.GetEntityUUID(existing)};
        const EntityTarget zeroID{.Owner = &scene, .ID = UUID{0}};

        for (const EntityTarget& target : {EntityTarget{}, noOwner, zeroID}) {
            EditHistory history;
            history.RecordAppliedEdit(DuplicateEntityEdit{.Target = target});
            EXPECT_FALSE(history.Undo(scene));
            EXPECT_TRUE(history.CanUndo());
            EXPECT_FALSE(history.CanRedo());
            EXPECT_EQ(scene.GetEntityName(existing), "Existing");
        }
    }

    TEST(DuplicateEntityEditTests, ForeignSceneWithMatchingUUIDCannotUndoOrRedo) {
        Scene scene;
        Scene foreignScene;
        EditHistory history;
        const Entity source = scene.CreateEntity("Source");
        const Entity duplicate = DuplicateAndRecord(scene, history, source);
        const UUID id = scene.GetEntityUUID(duplicate);
        const Entity foreign = foreignScene.CreateEntityWithUUID(id, "Foreign");

        EXPECT_FALSE(history.Undo(foreignScene));
        EXPECT_TRUE(history.CanUndo());
        EXPECT_TRUE(scene.IsValid(duplicate));
        ASSERT_TRUE(history.Undo(scene));
        EXPECT_FALSE(history.Redo(foreignScene));
        EXPECT_TRUE(history.CanRedo());
        EXPECT_FALSE(scene.FindEntityByUUID(id).IsValid());
        EXPECT_TRUE(foreignScene.IsValid(foreign));
        EXPECT_EQ(foreignScene.GetEntityName(foreign), "Foreign");
        ASSERT_TRUE(history.Redo(scene));
        EXPECT_TRUE(scene.FindEntityByUUID(id).IsValid());
    }

    TEST(DuplicateEntityEditTests, UndoRefusesToDestroyUnrecordedChildren) {
        Scene scene;
        EditHistory history;
        const Entity source = scene.CreateEntity();
        const Entity duplicate = DuplicateAndRecord(scene, history, source);
        const Entity child = scene.CreateEntity("Child");
        ASSERT_TRUE(scene.SetParent(child, duplicate));

        EXPECT_FALSE(history.Undo(scene));
        EXPECT_TRUE(history.CanUndo());
        EXPECT_TRUE(scene.IsValid(duplicate));
        EXPECT_TRUE(scene.IsValid(child));
        EXPECT_EQ(scene.GetParent(child), duplicate);
        ASSERT_TRUE(scene.ClearParent(child));
        ASSERT_TRUE(history.Undo(scene));
        EXPECT_FALSE(scene.IsValid(duplicate));
        EXPECT_TRUE(scene.IsValid(child));
    }

    TEST(DuplicateEntityEditTests, MissingDuplicateCannotUndoIntoUnrelatedReplacement) {
        Scene scene;
        EditHistory history;
        const Entity source = scene.CreateEntity();
        const Entity duplicate = DuplicateAndRecord(scene, history, source);
        ASSERT_TRUE(scene.DestroyEntity(duplicate));
        const Entity replacement = scene.CreateEntity("Replacement");

        EXPECT_FALSE(history.Undo(scene));
        EXPECT_TRUE(history.CanUndo());
        EXPECT_FALSE(history.CanRedo());
        EXPECT_TRUE(scene.IsValid(replacement));
        EXPECT_EQ(scene.GetEntityName(replacement), "Replacement");
    }

    TEST(DuplicateEntityEditTests, RedoRejectsUUIDCollisionAndCanRetryAfterRemoval) {
        Scene scene;
        EditHistory history;
        const Entity source = scene.CreateEntity("Source");
        const Entity duplicate = DuplicateAndRecord(scene, history, source);
        const UUID id = scene.GetEntityUUID(duplicate);
        ASSERT_TRUE(history.Undo(scene));
        const Entity collision = scene.CreateEntityWithUUID(id, "Occupied");
        scene.GetEntityTransform(collision).Translation.x = 99.0F;

        EXPECT_FALSE(history.Redo(scene));
        EXPECT_TRUE(history.CanRedo());
        EXPECT_FALSE(history.CanUndo());
        EXPECT_EQ(scene.FindEntityByUUID(id), collision);
        EXPECT_EQ(scene.GetEntityName(collision), "Occupied");
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(collision).Translation.x, 99.0F);
        ASSERT_TRUE(scene.DestroyEntity(collision));
        ASSERT_TRUE(history.Redo(scene));
        EXPECT_EQ(scene.GetEntityName(scene.FindEntityByUUID(id)), "Source Copy");
    }

    TEST(DuplicateEntityEditTests, NewEditAfterUndoDiscardsDuplicationRedoBranch) {
        Scene scene;
        EditHistory history;
        const Entity source = scene.CreateEntity("Source");
        const Entity duplicate = DuplicateAndRecord(scene, history, source);
        const UUID id = scene.GetEntityUUID(duplicate);
        ASSERT_TRUE(history.Undo(scene));
        scene.SetEntityName(source, "Renamed");
        history.RecordAppliedEdit(NameEdit{TargetFor(scene, source), "Source", "Renamed"});

        EXPECT_FALSE(history.CanRedo());
        EXPECT_FALSE(history.Redo(scene));
        EXPECT_FALSE(scene.FindEntityByUUID(id).IsValid());
        ASSERT_TRUE(history.Undo(scene));
        EXPECT_EQ(scene.GetEntityName(source), "Source");
        EXPECT_FALSE(history.CanUndo());
    }

    TEST(DuplicateEntityEditTests, ActiveInspectorTransactionBlocksDuplicationUndoAndRedo) {
        Scene scene;
        EditHistory history;
        const Entity source = scene.CreateEntity();
        const Entity duplicate = DuplicateAndRecord(scene, history, source);
        const UUID id = scene.GetEntityUUID(duplicate);
        ASSERT_TRUE(history.BeginEdit(scene, source, scene.GetEntityTransform(source)));

        EXPECT_FALSE(history.Undo(scene));
        EXPECT_TRUE(scene.IsValid(duplicate));
        ASSERT_TRUE(history.CancelEdit(scene));
        ASSERT_TRUE(history.Undo(scene));
        ASSERT_TRUE(history.BeginEdit(scene, source, scene.GetEntityName(source)));
        EXPECT_FALSE(history.Redo(scene));
        EXPECT_FALSE(scene.FindEntityByUUID(id).IsValid());
        ASSERT_TRUE(history.CancelEdit(scene));
        ASSERT_TRUE(history.Redo(scene));
        EXPECT_TRUE(scene.FindEntityByUUID(id).IsValid());
    }

    TEST(DuplicateEntityEditTests, CapacityDropsRecordsWithoutDestroyingLiveDuplicates) {
        Scene scene;
        EditHistory history;
        const Entity source = scene.CreateEntity();
        std::vector<Entity> duplicates;
        duplicates.reserve(101);
        for (int index = 0; index < 101; ++index) {
            duplicates.push_back(DuplicateAndRecord(scene, history, source));
        }

        for (int index = 0; index < 100; ++index) {
            ASSERT_TRUE(history.Undo(scene));
        }

        EXPECT_FALSE(history.CanUndo());
        EXPECT_TRUE(scene.IsValid(source));
        EXPECT_TRUE(scene.IsValid(duplicates.front()));
        for (std::size_t index = 1; index < duplicates.size(); ++index) {
            EXPECT_FALSE(scene.IsValid(duplicates[index]));
        }
    }
}
