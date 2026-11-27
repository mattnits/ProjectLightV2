#include <gtest/gtest.h>

#include "ProjectLight/Editor/History/TransformHistory.h"
#include "ProjectLight/Scene/Scene.h"

namespace ProjectLight
{
    namespace
    {
        void ExpectTransform(const TransformComponent& actual, const TransformComponent& expected) {
            for (int axis = 0; axis < 3; ++axis) {
                EXPECT_FLOAT_EQ(actual.Translation[axis], expected.Translation[axis]);
                EXPECT_FLOAT_EQ(actual.Rotation[axis], expected.Rotation[axis]);
                EXPECT_FLOAT_EQ(actual.Scale[axis], expected.Scale[axis]);
            }
        }

        void ApplyTranslation(Scene& scene, TransformHistory& history, Entity entity, float x) {
            const TransformComponent before = scene.GetEntityTransform(entity);
            scene.GetEntityTransform(entity).Translation.x = x;
            history.RecordAppliedEdit({entity, before, scene.GetEntityTransform(entity)});
        }
    }

    TEST(TransformHistoryTests, EmptyHistoryCannotUndoOrRedo) {
        Scene scene;
        TransformHistory history;

        EXPECT_FALSE(history.CanUndo());
        EXPECT_FALSE(history.CanRedo());
        EXPECT_FALSE(history.Undo(scene));
        EXPECT_FALSE(history.Redo(scene));
    }

    TEST(TransformHistoryTests, UndoAndRedoRestoreAllTransformFields) {
        Scene scene;
        TransformHistory history;
        const Entity entity = scene.CreateEntity();
        const TransformComponent before{
            .Translation = {1.0F, 2.0F, 3.0F},
            .Rotation = {10.0F, 20.0F, 30.0F},
            .Scale = {2.0F, 3.0F, 4.0F},
        };
        const TransformComponent after{
            .Translation = {-4.0F, 5.0F, 6.0F},
            .Rotation = {40.0F, -50.0F, 60.0F},
            .Scale = {5.0F, 6.0F, 7.0F},
        };
        scene.GetEntityTransform(entity) = after;
        history.RecordAppliedEdit({entity, before, after});

        EXPECT_TRUE(history.CanUndo());
        EXPECT_FALSE(history.CanRedo());
        ASSERT_TRUE(history.Undo(scene));
        ExpectTransform(scene.GetEntityTransform(entity), before);
        EXPECT_FALSE(history.CanUndo());
        EXPECT_TRUE(history.CanRedo());
        EXPECT_FALSE(history.Undo(scene));
        ASSERT_TRUE(history.Redo(scene));
        ExpectTransform(scene.GetEntityTransform(entity), after);
        EXPECT_TRUE(history.CanUndo());
        EXPECT_FALSE(history.CanRedo());
        EXPECT_FALSE(history.Redo(scene));
    }

    TEST(TransformHistoryTests, RecordsOwnSnapshotsWithoutReapplyingThem) {
        Scene scene;
        TransformHistory history;
        const Entity entity = scene.CreateEntity();
        TransformEdit edit{entity, {}, {}};
        edit.After.Translation.x = 5.0F;
        scene.GetEntityTransform(entity) = edit.After;
        history.RecordAppliedEdit(edit);
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 5.0F);

        edit.Before.Translation.x = 100.0F;
        edit.After.Translation.x = 200.0F;
        ASSERT_TRUE(history.Undo(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 0.0F);
        ASSERT_TRUE(history.Redo(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 5.0F);
    }

    TEST(TransformHistoryTests, EditsAcrossEntitiesUndoAndRedoInOrder) {
        Scene scene;
        TransformHistory history;
        const Entity first = scene.CreateEntity();
        const Entity second = scene.CreateEntity();
        ApplyTranslation(scene, history, first, 1.0F);
        ApplyTranslation(scene, history, second, 2.0F);
        ApplyTranslation(scene, history, first, 3.0F);

        ASSERT_TRUE(history.Undo(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(first).Translation.x, 1.0F);
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(second).Translation.x, 2.0F);
        ASSERT_TRUE(history.Undo(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(second).Translation.x, 0.0F);
        ASSERT_TRUE(history.Undo(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(first).Translation.x, 0.0F);
        ASSERT_TRUE(history.Redo(scene));
        ASSERT_TRUE(history.Redo(scene));
        ASSERT_TRUE(history.Redo(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(first).Translation.x, 3.0F);
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(second).Translation.x, 2.0F);
    }

    TEST(TransformHistoryTests, NewEditAfterUndoDiscardsRedoBranch) {
        Scene scene;
        TransformHistory history;
        const Entity entity = scene.CreateEntity();
        ApplyTranslation(scene, history, entity, 1.0F);
        ApplyTranslation(scene, history, entity, 2.0F);
        ASSERT_TRUE(history.Undo(scene));
        ApplyTranslation(scene, history, entity, 3.0F);

        EXPECT_FALSE(history.CanRedo());
        ASSERT_TRUE(history.Undo(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 1.0F);
        ASSERT_TRUE(history.Undo(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 0.0F);
        ASSERT_TRUE(history.Redo(scene));
        ASSERT_TRUE(history.Redo(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 3.0F);
        EXPECT_FALSE(history.Redo(scene));
    }

    TEST(TransformHistoryTests, UnchangedEditPreservesRedoBranch) {
        Scene scene;
        TransformHistory history;
        const Entity entity = scene.CreateEntity();
        ApplyTranslation(scene, history, entity, 1.0F);
        ASSERT_TRUE(history.Undo(scene));
        const TransformComponent current = scene.GetEntityTransform(entity);
        history.RecordAppliedEdit({entity, current, current});

        EXPECT_FALSE(history.CanUndo());
        ASSERT_TRUE(history.CanRedo());
        ASSERT_TRUE(history.Redo(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 1.0F);
    }

    TEST(TransformHistoryTests, RotationOnlyAndScaleOnlyChangesAreRecorded) {
        Scene scene;
        TransformHistory history;
        const Entity entity = scene.CreateEntity();
        const TransformComponent initial = scene.GetEntityTransform(entity);
        scene.GetEntityTransform(entity).Rotation.y = 45.0F;
        const TransformComponent rotated = scene.GetEntityTransform(entity);
        history.RecordAppliedEdit({entity, initial, rotated});
        scene.GetEntityTransform(entity).Scale.z = 2.0F;
        const TransformComponent scaled = scene.GetEntityTransform(entity);
        history.RecordAppliedEdit({entity, rotated, scaled});

        ASSERT_TRUE(history.Undo(scene));
        ExpectTransform(scene.GetEntityTransform(entity), rotated);
        ASSERT_TRUE(history.Undo(scene));
        ExpectTransform(scene.GetEntityTransform(entity), initial);
        ASSERT_TRUE(history.Redo(scene));
        ASSERT_TRUE(history.Redo(scene));
        ExpectTransform(scene.GetEntityTransform(entity), scaled);
    }

    TEST(TransformHistoryTests, CapacityDropsOldestEditsAndRetainsNewestHundred) {
        Scene scene;
        TransformHistory history;
        const Entity entity = scene.CreateEntity();
        for (int step = 1; step <= 105; ++step) {
            ApplyTranslation(scene, history, entity, static_cast<float>(step));
        }

        for (int remaining = 0; remaining < 100; ++remaining) {
            ASSERT_TRUE(history.Undo(scene));
        }
        EXPECT_FALSE(history.CanUndo());
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 5.0F);
        for (int remaining = 0; remaining < 100; ++remaining) {
            ASSERT_TRUE(history.Redo(scene));
        }
        EXPECT_FALSE(history.CanRedo());
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 105.0F);
    }

    TEST(TransformHistoryTests, ClearRemovesBothBranchesAndAllowsReuse) {
        Scene scene;
        TransformHistory history;
        const Entity entity = scene.CreateEntity();
        ApplyTranslation(scene, history, entity, 1.0F);
        ApplyTranslation(scene, history, entity, 2.0F);
        ASSERT_TRUE(history.Undo(scene));
        history.Clear();

        EXPECT_FALSE(history.CanUndo());
        EXPECT_FALSE(history.CanRedo());
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 1.0F);
        ApplyTranslation(scene, history, entity, 3.0F);
        ASSERT_TRUE(history.Undo(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 1.0F);
        EXPECT_FALSE(history.Undo(scene));
    }

    TEST(TransformHistoryTests, ForeignSceneRejectionPreservesUndoAndRedoPositions) {
        Scene scene;
        Scene foreignScene;
        TransformHistory history;
        const Entity entity = scene.CreateEntity();
        const Entity foreignEntity = foreignScene.CreateEntity();
        ASSERT_EQ(entity.GetHandle(), foreignEntity.GetHandle());
        ApplyTranslation(scene, history, entity, 5.0F);

        EXPECT_FALSE(history.Undo(foreignScene));
        EXPECT_TRUE(history.CanUndo());
        EXPECT_FALSE(history.CanRedo());
        EXPECT_FLOAT_EQ(foreignScene.GetEntityTransform(foreignEntity).Translation.x, 0.0F);
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 5.0F);
        ASSERT_TRUE(history.Undo(scene));
        EXPECT_FALSE(history.Redo(foreignScene));
        EXPECT_FALSE(history.CanUndo());
        EXPECT_TRUE(history.CanRedo());
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 0.0F);
        ASSERT_TRUE(history.Redo(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 5.0F);
    }

    TEST(TransformHistoryTests, DestroyedTargetCannotUndoIntoReplacementEntity) {
        Scene scene;
        TransformHistory history;
        const Entity entity = scene.CreateEntity();
        ApplyTranslation(scene, history, entity, 5.0F);
        ASSERT_TRUE(scene.DestroyEntity(entity));
        const Entity replacement = scene.CreateEntity();
        scene.GetEntityTransform(replacement).Translation.x = 20.0F;

        EXPECT_FALSE(history.Undo(scene));
        EXPECT_TRUE(history.CanUndo());
        EXPECT_FALSE(history.CanRedo());
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(replacement).Translation.x, 20.0F);
    }

    TEST(TransformHistoryTests, DestroyedTargetCannotRedo) {
        Scene scene;
        TransformHistory history;
        const Entity entity = scene.CreateEntity();
        ApplyTranslation(scene, history, entity, 5.0F);
        ASSERT_TRUE(history.Undo(scene));
        ASSERT_TRUE(scene.DestroyEntity(entity));

        EXPECT_FALSE(history.Redo(scene));
        EXPECT_FALSE(history.CanUndo());
        EXPECT_TRUE(history.CanRedo());
    }

    TEST(TransformHistoryTests, CommitAndCancelWithoutActiveEditFailSafely) {
        Scene scene;
        TransformHistory history;

        EXPECT_FALSE(history.HasActiveEdit());
        EXPECT_FALSE(history.CommitEdit(scene));
        EXPECT_FALSE(history.CancelEdit(scene));
        EXPECT_FALSE(history.CanUndo());
        EXPECT_FALSE(history.CanRedo());
    }

    TEST(TransformHistoryTests, BeginRejectsInvalidAndNestedEditsAndOwnsOriginalSnapshot) {
        Scene scene;
        TransformHistory history;
        const Entity first = scene.CreateEntity();
        const Entity second = scene.CreateEntity();
        TransformComponent before = scene.GetEntityTransform(first);
        EXPECT_FALSE(history.BeginEdit(Entity{}, before));
        EXPECT_FALSE(history.HasActiveEdit());
        ASSERT_TRUE(history.BeginEdit(first, before));
        EXPECT_TRUE(history.HasActiveEdit());
        before.Translation.x = 100.0F;
        scene.GetEntityTransform(first).Translation.x = 5.0F;
        scene.GetEntityTransform(second).Translation.x = 10.0F;

        EXPECT_FALSE(history.BeginEdit(second, scene.GetEntityTransform(second)));
        ASSERT_TRUE(history.CancelEdit(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(first).Translation.x, 0.0F);
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(second).Translation.x, 10.0F);

        ASSERT_TRUE(scene.DestroyEntity(first));
        EXPECT_FALSE(history.BeginEdit(first, before));
        EXPECT_FALSE(history.HasActiveEdit());
    }

    TEST(TransformHistoryTests, CommitRecordsWholeDragAsOneUndoableEdit) {
        Scene scene;
        TransformHistory history;
        const Entity entity = scene.CreateEntity();
        const TransformComponent before = scene.GetEntityTransform(entity);
        ASSERT_TRUE(history.BeginEdit(entity, before));

        for (int frame = 1; frame <= 10; ++frame) {
            scene.GetEntityTransform(entity).Translation.x = static_cast<float>(frame);
        }
        scene.GetEntityTransform(entity).Rotation.y = 45.0F;
        scene.GetEntityTransform(entity).Scale.z = 2.0F;
        const TransformComponent after = scene.GetEntityTransform(entity);
        ASSERT_TRUE(history.CommitEdit(scene));

        EXPECT_FALSE(history.HasActiveEdit());
        ExpectTransform(scene.GetEntityTransform(entity), after);
        ASSERT_TRUE(history.Undo(scene));
        ExpectTransform(scene.GetEntityTransform(entity), before);
        EXPECT_FALSE(history.CanUndo());
        ASSERT_TRUE(history.Redo(scene));
        ExpectTransform(scene.GetEntityTransform(entity), after);
        EXPECT_FALSE(history.CanRedo());
    }

    TEST(TransformHistoryTests, ActiveEditBlocksUndoAndRedoWithoutMovingHistory) {
        Scene scene;
        TransformHistory history;
        const Entity entity = scene.CreateEntity();
        ApplyTranslation(scene, history, entity, 1.0F);
        ApplyTranslation(scene, history, entity, 2.0F);
        ASSERT_TRUE(history.Undo(scene));
        ASSERT_TRUE(history.CanUndo());
        ASSERT_TRUE(history.CanRedo());
        ASSERT_TRUE(history.BeginEdit(entity, scene.GetEntityTransform(entity)));
        scene.GetEntityTransform(entity).Translation.x = 3.0F;

        EXPECT_FALSE(history.CanUndo());
        EXPECT_FALSE(history.CanRedo());
        EXPECT_FALSE(history.Undo(scene));
        EXPECT_FALSE(history.Redo(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 3.0F);
        ASSERT_TRUE(history.CancelEdit(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 1.0F);
        ASSERT_TRUE(history.CanUndo());
        ASSERT_TRUE(history.CanRedo());
        ASSERT_TRUE(history.Redo(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 2.0F);
    }

    TEST(TransformHistoryTests, CancelRestoresAllFieldsWithoutAddingHistory) {
        Scene scene;
        TransformHistory history;
        const Entity entity = scene.CreateEntity();
        const TransformComponent before{
            .Translation = {1.0F, 2.0F, 3.0F},
            .Rotation = {10.0F, 20.0F, 30.0F},
            .Scale = {2.0F, 3.0F, 4.0F},
        };
        scene.GetEntityTransform(entity) = before;
        ASSERT_TRUE(history.BeginEdit(entity, before));
        scene.GetEntityTransform(entity) = TransformComponent{};

        ASSERT_TRUE(history.CancelEdit(scene));
        ExpectTransform(scene.GetEntityTransform(entity), before);
        EXPECT_FALSE(history.HasActiveEdit());
        EXPECT_FALSE(history.CanUndo());
        EXPECT_FALSE(history.CanRedo());
    }

    TEST(TransformHistoryTests, UnchangedCommitPreservesExistingRedoBranch) {
        Scene scene;
        TransformHistory history;
        const Entity entity = scene.CreateEntity();
        ApplyTranslation(scene, history, entity, 5.0F);
        ASSERT_TRUE(history.Undo(scene));
        const TransformComponent before = scene.GetEntityTransform(entity);

        ASSERT_TRUE(history.BeginEdit(entity, before));
        ASSERT_TRUE(history.CommitEdit(scene));
        EXPECT_FALSE(history.HasActiveEdit());
        EXPECT_FALSE(history.CanUndo());
        EXPECT_TRUE(history.CanRedo());

        ASSERT_TRUE(history.BeginEdit(entity, before));
        scene.GetEntityTransform(entity).Translation.x = 10.0F;
        scene.GetEntityTransform(entity) = before;
        ASSERT_TRUE(history.CommitEdit(scene));
        EXPECT_FALSE(history.CanUndo());
        ASSERT_TRUE(history.Redo(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 5.0F);
    }

    TEST(TransformHistoryTests, ForeignSceneCannotCommitOrCancelActiveEdit) {
        Scene scene;
        Scene foreignScene;
        TransformHistory history;
        const Entity entity = scene.CreateEntity();
        const Entity foreignEntity = foreignScene.CreateEntity();
        ASSERT_EQ(entity.GetHandle(), foreignEntity.GetHandle());
        ASSERT_TRUE(history.BeginEdit(entity, scene.GetEntityTransform(entity)));
        scene.GetEntityTransform(entity).Translation.x = 5.0F;

        EXPECT_FALSE(history.CommitEdit(foreignScene));
        EXPECT_FALSE(history.CancelEdit(foreignScene));
        EXPECT_TRUE(history.HasActiveEdit());
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 5.0F);
        EXPECT_FLOAT_EQ(foreignScene.GetEntityTransform(foreignEntity).Translation.x, 0.0F);
        ASSERT_TRUE(history.CommitEdit(scene));
        ASSERT_TRUE(history.Undo(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 0.0F);
    }

    TEST(TransformHistoryTests, DeletedActiveTargetFailsSafelyUntilHistoryIsCleared) {
        Scene scene;
        TransformHistory history;
        const Entity entity = scene.CreateEntity();
        ASSERT_TRUE(history.BeginEdit(entity, scene.GetEntityTransform(entity)));
        ASSERT_TRUE(scene.DestroyEntity(entity));
        const Entity replacement = scene.CreateEntity();
        scene.GetEntityTransform(replacement).Translation.x = 20.0F;

        EXPECT_FALSE(history.CommitEdit(scene));
        EXPECT_FALSE(history.CancelEdit(scene));
        EXPECT_TRUE(history.HasActiveEdit());
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(replacement).Translation.x, 20.0F);
        history.Clear();
        EXPECT_FALSE(history.HasActiveEdit());
        ASSERT_TRUE(history.BeginEdit(replacement, scene.GetEntityTransform(replacement)));
        ASSERT_TRUE(history.CancelEdit(scene));
    }

    TEST(TransformHistoryTests, ClearDiscardsActiveTransactionWithoutRevertingLiveTransform) {
        Scene scene;
        TransformHistory history;
        const Entity entity = scene.CreateEntity();
        ApplyTranslation(scene, history, entity, 1.0F);
        ApplyTranslation(scene, history, entity, 2.0F);
        ASSERT_TRUE(history.Undo(scene));
        ASSERT_TRUE(history.BeginEdit(entity, scene.GetEntityTransform(entity)));
        scene.GetEntityTransform(entity).Translation.x = 10.0F;

        history.Clear();

        EXPECT_FALSE(history.HasActiveEdit());
        EXPECT_FALSE(history.CanUndo());
        EXPECT_FALSE(history.CanRedo());
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 10.0F);
        EXPECT_FALSE(history.CommitEdit(scene));
        EXPECT_FALSE(history.CancelEdit(scene));
        ASSERT_TRUE(history.BeginEdit(entity, scene.GetEntityTransform(entity)));
        scene.GetEntityTransform(entity).Translation.x = 20.0F;
        ASSERT_TRUE(history.CommitEdit(scene));
        ASSERT_TRUE(history.Undo(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 10.0F);
        EXPECT_FALSE(history.CanUndo());
    }

    TEST(TransformHistoryTests, DefaultInvalidTargetFailsSafely) {
        Scene scene;
        TransformHistory history;
        TransformEdit edit;
        edit.After.Translation.x = 1.0F;
        history.RecordAppliedEdit(edit);

        EXPECT_FALSE(history.Undo(scene));
        EXPECT_TRUE(history.CanUndo());
        EXPECT_FALSE(history.CanRedo());
    }
}
