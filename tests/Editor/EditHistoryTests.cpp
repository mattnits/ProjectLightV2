#include <glm/gtc/quaternion.hpp>
#include <glm/trigonometric.hpp>
#include <gtest/gtest.h>
#include <string>

#include "ProjectLight/Core/UUID.h"
#include "ProjectLight/Editor/History/EditHistory.h"
#include "ProjectLight/Editor/History/EntityTarget.h"
#include "ProjectLight/Editor/History/MeshVisibilityEdit.h"
#include "ProjectLight/Editor/History/NameEdit.h"
#include "ProjectLight/Scene/Components/MeshRendererComponent.h"
#include "ProjectLight/Scene/Scene.h"

namespace ProjectLight
{
    namespace
    {
        EntityTarget MakeTarget(Scene& scene, Entity entity) {
            return {.Owner = &scene, .ID = scene.GetEntityUUID(entity)};
        }

        void ExpectTransform(const TransformComponent& actual, const TransformComponent& expected) {
            for (int axis = 0; axis < 3; ++axis) {
                EXPECT_FLOAT_EQ(actual.Translation[axis], expected.Translation[axis]);
                EXPECT_FLOAT_EQ(actual.Rotation[axis], expected.Rotation[axis]);
                EXPECT_FLOAT_EQ(actual.Scale[axis], expected.Scale[axis]);
            }
        }

        void ApplyTranslation(Scene& scene, EditHistory& history, Entity entity, float x) {
            const TransformComponent before = scene.GetEntityTransform(entity);
            scene.GetEntityTransform(entity).Translation.x = x;
            history.RecordAppliedEdit(
                {MakeTarget(scene, entity), before, scene.GetEntityTransform(entity)});
        }

        void ApplyName(Scene& scene, EditHistory& history, Entity entity, const std::string& name) {
            const std::string before = scene.GetEntityName(entity);
            scene.SetEntityName(entity, name);
            history.RecordAppliedEdit(
                NameEdit{MakeTarget(scene, entity), before, scene.GetEntityName(entity)});
        }

        void ApplyVisibility(Scene& scene, EditHistory& history, Entity entity, bool visible) {
            MeshRendererComponent& renderer = scene.GetComponent<MeshRendererComponent>(entity);
            const bool before = renderer.IsVisible;
            renderer.IsVisible = visible;
            history.RecordAppliedEdit(
                MeshVisibilityEdit{MakeTarget(scene, entity), before, visible});
        }
    }

    TEST(EditHistoryTests, EmptyHistoryCannotUndoOrRedo) {
        Scene scene;
        EditHistory history;

        EXPECT_FALSE(history.CanUndo());
        EXPECT_FALSE(history.CanRedo());
        EXPECT_FALSE(history.Undo(scene));
        EXPECT_FALSE(history.Redo(scene));
    }

    TEST(EditHistoryTests, ChangeRevisionAdvancesOnlyForSuccessfulChanges) {
        Scene scene;
        Scene foreignScene;
        EditHistory history;
        const Entity entity = scene.CreateEntity();
        const TransformComponent unchanged = scene.GetEntityTransform(entity);

        EXPECT_EQ(history.GetChangeRevision(), 0U);
        history.RecordAppliedEdit({MakeTarget(scene, entity), unchanged, unchanged});
        EXPECT_EQ(history.GetChangeRevision(), 0U);

        ApplyTranslation(scene, history, entity, 1.0F);
        EXPECT_EQ(history.GetChangeRevision(), 1U);
        EXPECT_FALSE(history.Undo(foreignScene));
        EXPECT_EQ(history.GetChangeRevision(), 1U);

        history.Clear();
        EXPECT_EQ(history.GetChangeRevision(), 1U);
        EXPECT_FALSE(history.Undo(scene));
        EXPECT_EQ(history.GetChangeRevision(), 1U);

        ApplyTranslation(scene, history, entity, 2.0F);
        EXPECT_EQ(history.GetChangeRevision(), 2U);
        ASSERT_TRUE(history.Undo(scene));
        EXPECT_EQ(history.GetChangeRevision(), 3U);
        ASSERT_TRUE(history.Redo(scene));
        EXPECT_EQ(history.GetChangeRevision(), 4U);
        EXPECT_FALSE(history.Redo(scene));
        EXPECT_EQ(history.GetChangeRevision(), 4U);
    }

    TEST(EditHistoryTests, ChangeRevisionWaitsForTransactionCommit) {
        Scene scene;
        EditHistory history;
        const Entity entity = scene.CreateEntity();

        ASSERT_TRUE(history.BeginEdit(scene, entity, scene.GetEntityTransform(entity)));
        scene.GetEntityTransform(entity).Translation.x = 3.0F;
        EXPECT_EQ(history.GetChangeRevision(), 0U);
        ASSERT_TRUE(history.CommitEdit(scene));
        EXPECT_EQ(history.GetChangeRevision(), 1U);

        ASSERT_TRUE(history.BeginEdit(scene, entity, scene.GetEntityTransform(entity)));
        scene.GetEntityTransform(entity).Translation.x = 5.0F;
        ASSERT_TRUE(history.CancelEdit(scene));
        EXPECT_EQ(history.GetChangeRevision(), 1U);
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 3.0F);
    }

    TEST(EditHistoryTests, UndoAndRedoRestoreAllTransformFields) {
        Scene scene;
        EditHistory history;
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
        history.RecordAppliedEdit({MakeTarget(scene, entity), before, after});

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

    TEST(EditHistoryTests, RecordsOwnSnapshotsWithoutReapplyingThem) {
        Scene scene;
        EditHistory history;
        const Entity entity = scene.CreateEntity();
        TransformEdit edit{MakeTarget(scene, entity), {}, {}};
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

    TEST(EditHistoryTests, EditsAcrossEntitiesUndoAndRedoInOrder) {
        Scene scene;
        EditHistory history;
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

    TEST(EditHistoryTests, NewEditAfterUndoDiscardsRedoBranch) {
        Scene scene;
        EditHistory history;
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

    TEST(EditHistoryTests, UnchangedEditPreservesRedoBranch) {
        Scene scene;
        EditHistory history;
        const Entity entity = scene.CreateEntity();
        ApplyTranslation(scene, history, entity, 1.0F);
        ASSERT_TRUE(history.Undo(scene));
        const TransformComponent current = scene.GetEntityTransform(entity);
        history.RecordAppliedEdit({MakeTarget(scene, entity), current, current});

        EXPECT_FALSE(history.CanUndo());
        ASSERT_TRUE(history.CanRedo());
        ASSERT_TRUE(history.Redo(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 1.0F);
    }

    TEST(EditHistoryTests, RotationOnlyAndScaleOnlyChangesAreRecorded) {
        Scene scene;
        EditHistory history;
        const Entity entity = scene.CreateEntity();
        const TransformComponent initial = scene.GetEntityTransform(entity);
        scene.GetEntityTransform(entity).Rotation.y = 45.0F;
        const TransformComponent rotated = scene.GetEntityTransform(entity);
        history.RecordAppliedEdit({MakeTarget(scene, entity), initial, rotated});
        scene.GetEntityTransform(entity).Scale.z = 2.0F;
        const TransformComponent scaled = scene.GetEntityTransform(entity);
        history.RecordAppliedEdit({MakeTarget(scene, entity), rotated, scaled});

        ASSERT_TRUE(history.Undo(scene));
        ExpectTransform(scene.GetEntityTransform(entity), rotated);
        ASSERT_TRUE(history.Undo(scene));
        ExpectTransform(scene.GetEntityTransform(entity), initial);
        ASSERT_TRUE(history.Redo(scene));
        ASSERT_TRUE(history.Redo(scene));
        ExpectTransform(scene.GetEntityTransform(entity), scaled);
    }

    TEST(EditHistoryTests, CapacityDropsOldestEditsAndRetainsNewestHundred) {
        Scene scene;
        EditHistory history;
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

    TEST(EditHistoryTests, ClearRemovesBothBranchesAndAllowsReuse) {
        Scene scene;
        EditHistory history;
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

    TEST(EditHistoryTests, ForeignSceneRejectionPreservesUndoAndRedoPositions) {
        Scene scene;
        Scene foreignScene;
        EditHistory history;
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

    TEST(EditHistoryTests, DestroyedTargetCannotUndoIntoReplacementEntity) {
        Scene scene;
        EditHistory history;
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

    TEST(EditHistoryTests, DestroyedTargetCannotRedo) {
        Scene scene;
        EditHistory history;
        const Entity entity = scene.CreateEntity();
        ApplyTranslation(scene, history, entity, 5.0F);
        ASSERT_TRUE(history.Undo(scene));
        ASSERT_TRUE(scene.DestroyEntity(entity));

        EXPECT_FALSE(history.Redo(scene));
        EXPECT_FALSE(history.CanUndo());
        EXPECT_TRUE(history.CanRedo());
    }

    TEST(EditHistoryTests, CommitAndCancelWithoutActiveEditFailSafely) {
        Scene scene;
        EditHistory history;

        EXPECT_FALSE(history.HasActiveEdit());
        EXPECT_FALSE(history.CommitEdit(scene));
        EXPECT_FALSE(history.CancelEdit(scene));
        EXPECT_FALSE(history.CanUndo());
        EXPECT_FALSE(history.CanRedo());
    }

    TEST(EditHistoryTests, BeginRejectsInvalidAndNestedEditsAndOwnsOriginalSnapshot) {
        Scene scene;
        EditHistory history;
        const Entity first = scene.CreateEntity();
        const Entity second = scene.CreateEntity();
        TransformComponent before = scene.GetEntityTransform(first);
        EXPECT_FALSE(history.BeginEdit(scene, Entity{}, before));
        EXPECT_FALSE(history.HasActiveEdit());
        ASSERT_TRUE(history.BeginEdit(scene, first, before));
        EXPECT_TRUE(history.HasActiveEdit());
        before.Translation.x = 100.0F;
        scene.GetEntityTransform(first).Translation.x = 5.0F;
        scene.GetEntityTransform(second).Translation.x = 10.0F;

        EXPECT_FALSE(history.BeginEdit(scene, second, scene.GetEntityTransform(second)));
        ASSERT_TRUE(history.CancelEdit(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(first).Translation.x, 0.0F);
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(second).Translation.x, 10.0F);

        ASSERT_TRUE(scene.DestroyEntity(first));
        EXPECT_FALSE(history.BeginEdit(scene, first, before));
        EXPECT_FALSE(history.HasActiveEdit());
    }

    TEST(EditHistoryTests, CommitRecordsWholeDragAsOneUndoableEdit) {
        Scene scene;
        EditHistory history;
        const Entity entity = scene.CreateEntity();
        const TransformComponent before = scene.GetEntityTransform(entity);
        ASSERT_TRUE(history.BeginEdit(scene, entity, before));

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

    TEST(EditHistoryTests, GizmoSceneOperationsUnderParentCommitAsOneUndoableEdit) {
        Scene scene;
        EditHistory history;
        const Entity parent = scene.CreateEntity();
        const Entity child = scene.CreateEntity();
        TransformComponent& parentTransform = scene.GetEntityTransform(parent);
        parentTransform.Translation = {10.0F, 0.0F, 0.0F};
        parentTransform.Rotation = {0.0F, 0.0F, 90.0F};
        parentTransform.Scale = {2.0F, 2.0F, 2.0F};
        ASSERT_TRUE(scene.SetParent(child, parent));

        const TransformComponent before = scene.GetEntityTransform(child);
        ASSERT_TRUE(history.BeginEdit(scene, child, before));
        ASSERT_TRUE(scene.SetWorldTranslation(child, {10.0F, 4.0F, 0.0F}));
        ASSERT_TRUE(scene.ApplyWorldRotationDelta(
            child, glm::angleAxis(glm::radians(90.0F), glm::vec3{0.0F, 0.0F, 1.0F})));
        ASSERT_TRUE(scene.ApplyLocalScaleRatio(child, {2.0F, 0.5F, 1.5F}));

        const TransformComponent after = scene.GetEntityTransform(child);
        EXPECT_NEAR(after.Translation.x, 2.0F, 0.0001F);
        EXPECT_NEAR(after.Translation.y, 0.0F, 0.0001F);
        EXPECT_NEAR(after.Rotation.z, 90.0F, 0.0001F);
        EXPECT_EQ(after.Scale, (glm::vec3{2.0F, 0.5F, 1.5F}));
        ASSERT_TRUE(history.CommitEdit(scene));

        ASSERT_TRUE(history.Undo(scene));
        ExpectTransform(scene.GetEntityTransform(child), before);
        EXPECT_FALSE(history.CanUndo());
        ASSERT_TRUE(history.Redo(scene));
        ExpectTransform(scene.GetEntityTransform(child), after);
        EXPECT_FALSE(history.CanRedo());
    }

    TEST(EditHistoryTests, RejectedGizmoSceneOperationDoesNotCreateUndoEntry) {
        Scene scene;
        EditHistory history;
        const Entity parent = scene.CreateEntity();
        const Entity child = scene.CreateEntity();
        scene.GetEntityTransform(parent).Scale = {0.0F, 1.0F, 1.0F};
        ASSERT_TRUE(scene.SetParent(child, parent));

        const TransformComponent before = scene.GetEntityTransform(child);
        ASSERT_TRUE(history.BeginEdit(scene, child, before));
        EXPECT_FALSE(scene.SetWorldTranslation(child, {1.0F, 2.0F, 3.0F}));
        ASSERT_TRUE(history.CommitEdit(scene));

        ExpectTransform(scene.GetEntityTransform(child), before);
        EXPECT_FALSE(history.CanUndo());
    }

    TEST(EditHistoryTests, ActiveEditBlocksUndoAndRedoWithoutMovingHistory) {
        Scene scene;
        EditHistory history;
        const Entity entity = scene.CreateEntity();
        ApplyTranslation(scene, history, entity, 1.0F);
        ApplyTranslation(scene, history, entity, 2.0F);
        ASSERT_TRUE(history.Undo(scene));
        ASSERT_TRUE(history.CanUndo());
        ASSERT_TRUE(history.CanRedo());
        ASSERT_TRUE(history.BeginEdit(scene, entity, scene.GetEntityTransform(entity)));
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

    TEST(EditHistoryTests, CancelRestoresAllFieldsWithoutAddingHistory) {
        Scene scene;
        EditHistory history;
        const Entity entity = scene.CreateEntity();
        const TransformComponent before{
            .Translation = {1.0F, 2.0F, 3.0F},
            .Rotation = {10.0F, 20.0F, 30.0F},
            .Scale = {2.0F, 3.0F, 4.0F},
        };
        scene.GetEntityTransform(entity) = before;
        ASSERT_TRUE(history.BeginEdit(scene, entity, before));
        scene.GetEntityTransform(entity) = TransformComponent{};

        ASSERT_TRUE(history.CancelEdit(scene));
        ExpectTransform(scene.GetEntityTransform(entity), before);
        EXPECT_FALSE(history.HasActiveEdit());
        EXPECT_FALSE(history.CanUndo());
        EXPECT_FALSE(history.CanRedo());
    }

    TEST(EditHistoryTests, UnchangedCommitPreservesExistingRedoBranch) {
        Scene scene;
        EditHistory history;
        const Entity entity = scene.CreateEntity();
        ApplyTranslation(scene, history, entity, 5.0F);
        ASSERT_TRUE(history.Undo(scene));
        const TransformComponent before = scene.GetEntityTransform(entity);

        ASSERT_TRUE(history.BeginEdit(scene, entity, before));
        ASSERT_TRUE(history.CommitEdit(scene));
        EXPECT_FALSE(history.HasActiveEdit());
        EXPECT_FALSE(history.CanUndo());
        EXPECT_TRUE(history.CanRedo());

        ASSERT_TRUE(history.BeginEdit(scene, entity, before));
        scene.GetEntityTransform(entity).Translation.x = 10.0F;
        scene.GetEntityTransform(entity) = before;
        ASSERT_TRUE(history.CommitEdit(scene));
        EXPECT_FALSE(history.CanUndo());
        ASSERT_TRUE(history.Redo(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 5.0F);
    }

    TEST(EditHistoryTests, ForeignSceneCannotCommitOrCancelActiveEdit) {
        Scene scene;
        Scene foreignScene;
        EditHistory history;
        const Entity entity = scene.CreateEntity();
        const Entity foreignEntity = foreignScene.CreateEntity();
        ASSERT_EQ(entity.GetHandle(), foreignEntity.GetHandle());
        ASSERT_TRUE(history.BeginEdit(scene, entity, scene.GetEntityTransform(entity)));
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

    TEST(EditHistoryTests, DeletedActiveTargetFailsSafelyUntilHistoryIsCleared) {
        Scene scene;
        EditHistory history;
        const Entity entity = scene.CreateEntity();
        ASSERT_TRUE(history.BeginEdit(scene, entity, scene.GetEntityTransform(entity)));
        ASSERT_TRUE(scene.DestroyEntity(entity));
        const Entity replacement = scene.CreateEntity();
        scene.GetEntityTransform(replacement).Translation.x = 20.0F;

        EXPECT_FALSE(history.CommitEdit(scene));
        EXPECT_FALSE(history.CancelEdit(scene));
        EXPECT_TRUE(history.HasActiveEdit());
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(replacement).Translation.x, 20.0F);
        history.Clear();
        EXPECT_FALSE(history.HasActiveEdit());
        ASSERT_TRUE(history.BeginEdit(scene, replacement, scene.GetEntityTransform(replacement)));
        ASSERT_TRUE(history.CancelEdit(scene));
    }

    TEST(EditHistoryTests, ClearDiscardsActiveTransactionWithoutRevertingLiveTransform) {
        Scene scene;
        EditHistory history;
        const Entity entity = scene.CreateEntity();
        ApplyTranslation(scene, history, entity, 1.0F);
        ApplyTranslation(scene, history, entity, 2.0F);
        ASSERT_TRUE(history.Undo(scene));
        ASSERT_TRUE(history.BeginEdit(scene, entity, scene.GetEntityTransform(entity)));
        scene.GetEntityTransform(entity).Translation.x = 10.0F;

        history.Clear();

        EXPECT_FALSE(history.HasActiveEdit());
        EXPECT_FALSE(history.CanUndo());
        EXPECT_FALSE(history.CanRedo());
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 10.0F);
        EXPECT_FALSE(history.CommitEdit(scene));
        EXPECT_FALSE(history.CancelEdit(scene));
        ASSERT_TRUE(history.BeginEdit(scene, entity, scene.GetEntityTransform(entity)));
        scene.GetEntityTransform(entity).Translation.x = 20.0F;
        ASSERT_TRUE(history.CommitEdit(scene));
        ASSERT_TRUE(history.Undo(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 10.0F);
        EXPECT_FALSE(history.CanUndo());
    }

    TEST(EditHistoryTests, NameRecordsOwnSnapshotsAndPreserveIdentityAndTransform) {
        Scene scene;
        EditHistory history;
        const std::string originalName = std::string(200, 'A') + " original";
        const std::string renamedName = std::string(300, 'B') + " renamed";
        const Entity entity = scene.CreateEntity(originalName);
        const UUID identity = scene.GetEntityUUID(entity);
        scene.GetEntityTransform(entity).Translation.x = 7.0F;
        const TransformComponent originalTransform = scene.GetEntityTransform(entity);
        NameEdit edit{MakeTarget(scene, entity), originalName, renamedName};
        scene.SetEntityName(entity, renamedName);
        history.RecordAppliedEdit(edit);
        EXPECT_EQ(scene.GetEntityName(entity), renamedName);
        edit.Before = "Overwritten before";
        edit.After = "Overwritten after";

        ASSERT_TRUE(history.Undo(scene));
        EXPECT_EQ(scene.GetEntityName(entity), originalName);
        EXPECT_FALSE(history.CanUndo());
        ASSERT_TRUE(history.Redo(scene));
        EXPECT_EQ(scene.GetEntityName(entity), renamedName);
        EXPECT_FALSE(history.CanRedo());
        EXPECT_EQ(scene.GetEntityUUID(entity), identity);
        ExpectTransform(scene.GetEntityTransform(entity), originalTransform);
    }

    TEST(EditHistoryTests, MixedEditsAcrossEntitiesPreserveChronologicalOrder) {
        Scene scene;
        EditHistory history;
        const Entity first = scene.CreateEntity("First");
        const Entity second = scene.CreateEntity("Second");
        ApplyTranslation(scene, history, first, 1.0F);
        ApplyName(scene, history, second, "Renamed second");
        ApplyTranslation(scene, history, first, 3.0F);

        ASSERT_TRUE(history.Undo(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(first).Translation.x, 1.0F);
        EXPECT_EQ(scene.GetEntityName(second), "Renamed second");
        ASSERT_TRUE(history.Undo(scene));
        EXPECT_EQ(scene.GetEntityName(second), "Second");
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(first).Translation.x, 1.0F);
        ASSERT_TRUE(history.Undo(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(first).Translation.x, 0.0F);
        EXPECT_FALSE(history.CanUndo());

        ASSERT_TRUE(history.Redo(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(first).Translation.x, 1.0F);
        EXPECT_EQ(scene.GetEntityName(second), "Second");
        ASSERT_TRUE(history.Redo(scene));
        EXPECT_EQ(scene.GetEntityName(second), "Renamed second");
        ASSERT_TRUE(history.Redo(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(first).Translation.x, 3.0F);
        EXPECT_EQ(scene.GetEntityName(first), "First");
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(second).Translation.x, 0.0F);
        EXPECT_FALSE(history.CanRedo());
    }

    TEST(EditHistoryTests, UnchangedNameRecordPreservesTransformRedoBranch) {
        Scene scene;
        EditHistory history;
        const Entity entity = scene.CreateEntity("Cube");
        ApplyTranslation(scene, history, entity, 5.0F);
        ASSERT_TRUE(history.Undo(scene));
        ApplyName(scene, history, entity, "Cube");

        EXPECT_FALSE(history.CanUndo());
        ASSERT_TRUE(history.CanRedo());
        ASSERT_TRUE(history.Redo(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 5.0F);
        EXPECT_EQ(scene.GetEntityName(entity), "Cube");
    }

    TEST(EditHistoryTests, NewNameEditReplacesTransformRedoBranch) {
        Scene scene;
        EditHistory history;
        const Entity entity = scene.CreateEntity("Cube");
        ApplyTranslation(scene, history, entity, 5.0F);
        ASSERT_TRUE(history.Undo(scene));
        ApplyName(scene, history, entity, "Player");

        EXPECT_FALSE(history.CanRedo());
        ASSERT_TRUE(history.Undo(scene));
        EXPECT_EQ(scene.GetEntityName(entity), "Cube");
        EXPECT_FALSE(history.CanUndo());
        ASSERT_TRUE(history.Redo(scene));
        EXPECT_EQ(scene.GetEntityName(entity), "Player");
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 0.0F);
        EXPECT_FALSE(history.CanRedo());
    }

    TEST(EditHistoryTests, NewTransformEditReplacesNameRedoBranch) {
        Scene scene;
        EditHistory history;
        const Entity entity = scene.CreateEntity("Cube");
        ApplyName(scene, history, entity, "Player");
        ASSERT_TRUE(history.Undo(scene));
        ApplyTranslation(scene, history, entity, 5.0F);

        EXPECT_FALSE(history.CanRedo());
        ASSERT_TRUE(history.Undo(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 0.0F);
        EXPECT_FALSE(history.CanUndo());
        ASSERT_TRUE(history.Redo(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 5.0F);
        EXPECT_EQ(scene.GetEntityName(entity), "Cube");
        EXPECT_FALSE(history.CanRedo());
    }

    TEST(EditHistoryTests, NameEditsRejectForeignSceneWithoutMovingHistory) {
        Scene scene;
        Scene foreignScene;
        EditHistory history;
        const Entity entity = scene.CreateEntity("Cube");
        const Entity foreignEntity = foreignScene.CreateEntity("Foreign");
        ASSERT_EQ(entity.GetHandle(), foreignEntity.GetHandle());
        ApplyName(scene, history, entity, "Player");

        EXPECT_FALSE(history.Undo(foreignScene));
        EXPECT_TRUE(history.CanUndo());
        EXPECT_FALSE(history.CanRedo());
        EXPECT_EQ(scene.GetEntityName(entity), "Player");
        EXPECT_EQ(foreignScene.GetEntityName(foreignEntity), "Foreign");
        ASSERT_TRUE(history.Undo(scene));
        EXPECT_FALSE(history.Redo(foreignScene));
        EXPECT_FALSE(history.CanUndo());
        EXPECT_TRUE(history.CanRedo());
        EXPECT_EQ(scene.GetEntityName(entity), "Cube");
        EXPECT_EQ(foreignScene.GetEntityName(foreignEntity), "Foreign");
        ASSERT_TRUE(history.Redo(scene));
        EXPECT_EQ(scene.GetEntityName(entity), "Player");
    }

    TEST(EditHistoryTests, DeletedNameTargetsCannotModifyReplacementEntities) {
        Scene scene;
        EditHistory history;
        const Entity entity = scene.CreateEntity("Cube");
        const EntityTarget target = MakeTarget(scene, entity);
        ApplyName(scene, history, entity, "Player");
        ASSERT_TRUE(history.Undo(scene));
        ASSERT_TRUE(scene.DestroyEntity(entity));
        const Entity replacement = scene.CreateEntity("Replacement");

        EXPECT_FALSE(history.Redo(scene));
        EXPECT_TRUE(history.CanRedo());
        EXPECT_EQ(scene.GetEntityName(replacement), "Replacement");

        history.Clear();
        history.RecordAppliedEdit(NameEdit{target, "Cube", "Player"});
        EXPECT_FALSE(history.Undo(scene));
        EXPECT_TRUE(history.CanUndo());
        EXPECT_EQ(scene.GetEntityName(replacement), "Replacement");
    }

    TEST(EditHistoryTests, MixedRecordsShareOneHundredEditCapacity) {
        Scene scene;
        EditHistory history;
        const Entity entity = scene.CreateEntity("Original");
        for (int step = 1; step <= 105; ++step) {
            if (step % 2 == 0) {
                ApplyName(scene, history, entity, "Name " + std::to_string(step));
            } else {
                ApplyTranslation(scene, history, entity, static_cast<float>(step));
            }
        }

        for (int count = 0; count < 100; ++count) {
            ASSERT_TRUE(history.Undo(scene));
        }
        EXPECT_FALSE(history.CanUndo());
        EXPECT_EQ(scene.GetEntityName(entity), "Name 4");
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 5.0F);

        for (int count = 0; count < 100; ++count) {
            ASSERT_TRUE(history.Redo(scene));
        }
        EXPECT_FALSE(history.CanRedo());
        EXPECT_EQ(scene.GetEntityName(entity), "Name 104");
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 105.0F);
    }

    TEST(EditHistoryTests, NameTransactionRecordsWholeTypingSessionAndOwnsInitialName) {
        Scene scene;
        EditHistory history;
        const Entity entity = scene.CreateEntity("Cube");
        std::string before = scene.GetEntityName(entity);
        ASSERT_TRUE(history.BeginEdit(scene, entity, before));
        before = "Changed snapshot source";

        scene.SetEntityName(entity, "P");
        scene.SetEntityName(entity, "Play");
        scene.SetEntityName(entity, "Player");
        EXPECT_TRUE(history.HasActiveEdit());
        EXPECT_FALSE(history.CanUndo());
        ASSERT_TRUE(history.CommitEdit(scene));
        EXPECT_FALSE(history.HasActiveEdit());
        EXPECT_EQ(scene.GetEntityName(entity), "Player");

        ASSERT_TRUE(history.Undo(scene));
        EXPECT_EQ(scene.GetEntityName(entity), "Cube");
        EXPECT_FALSE(history.CanUndo());
        ASSERT_TRUE(history.Redo(scene));
        EXPECT_EQ(scene.GetEntityName(entity), "Player");
        EXPECT_FALSE(history.CanRedo());
    }

    TEST(EditHistoryTests, NameAndTransformTransactionsRejectOverlappingEdits) {
        Scene scene;
        EditHistory history;
        const Entity first = scene.CreateEntity("First");
        const Entity second = scene.CreateEntity("Second");
        EXPECT_FALSE(history.BeginEdit(scene, Entity{}, std::string{"Invalid"}));
        EXPECT_FALSE(history.HasActiveEdit());

        ASSERT_TRUE(history.BeginEdit(scene, first, scene.GetEntityName(first)));
        scene.SetEntityName(first, "Renamed first");
        EXPECT_FALSE(history.BeginEdit(scene, second, scene.GetEntityName(second)));
        EXPECT_FALSE(history.BeginEdit(scene, second, scene.GetEntityTransform(second)));
        ASSERT_TRUE(history.CancelEdit(scene));
        EXPECT_EQ(scene.GetEntityName(first), "First");
        EXPECT_EQ(scene.GetEntityName(second), "Second");

        ASSERT_TRUE(history.BeginEdit(scene, first, scene.GetEntityTransform(first)));
        scene.GetEntityTransform(first).Translation.x = 5.0F;
        EXPECT_FALSE(history.BeginEdit(scene, second, scene.GetEntityName(second)));
        ASSERT_TRUE(history.CancelEdit(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(first).Translation.x, 0.0F);
        ASSERT_TRUE(scene.DestroyEntity(first));
        EXPECT_FALSE(history.BeginEdit(scene, first, std::string{"First"}));
        EXPECT_FALSE(history.HasActiveEdit());
    }

    TEST(EditHistoryTests, CancellingNameEditPreservesExistingMixedHistory) {
        Scene scene;
        EditHistory history;
        const Entity entity = scene.CreateEntity("Cube");
        ApplyTranslation(scene, history, entity, 5.0F);
        ApplyName(scene, history, entity, "Player");
        ASSERT_TRUE(history.Undo(scene));
        ASSERT_TRUE(history.BeginEdit(scene, entity, scene.GetEntityName(entity)));
        scene.SetEntityName(entity, "Cancelled name");

        EXPECT_FALSE(history.CanUndo());
        EXPECT_FALSE(history.CanRedo());
        EXPECT_FALSE(history.Undo(scene));
        EXPECT_FALSE(history.Redo(scene));
        EXPECT_EQ(scene.GetEntityName(entity), "Cancelled name");
        ASSERT_TRUE(history.CancelEdit(scene));
        EXPECT_EQ(scene.GetEntityName(entity), "Cube");
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 5.0F);
        EXPECT_TRUE(history.CanUndo());
        EXPECT_TRUE(history.CanRedo());
        ASSERT_TRUE(history.Redo(scene));
        EXPECT_EQ(scene.GetEntityName(entity), "Player");
        ASSERT_TRUE(history.Undo(scene));
        ASSERT_TRUE(history.Undo(scene));
        EXPECT_EQ(scene.GetEntityName(entity), "Cube");
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 0.0F);
        EXPECT_FALSE(history.CanUndo());
    }

    TEST(EditHistoryTests, UnchangedNameTransactionPreservesRedoBranch) {
        Scene scene;
        EditHistory history;
        const Entity entity = scene.CreateEntity("Cube");
        ApplyTranslation(scene, history, entity, 5.0F);
        ASSERT_TRUE(history.Undo(scene));

        ASSERT_TRUE(history.BeginEdit(scene, entity, scene.GetEntityName(entity)));
        ASSERT_TRUE(history.CommitEdit(scene));
        EXPECT_FALSE(history.HasActiveEdit());
        EXPECT_FALSE(history.CanUndo());
        EXPECT_TRUE(history.CanRedo());

        ASSERT_TRUE(history.BeginEdit(scene, entity, scene.GetEntityName(entity)));
        scene.SetEntityName(entity, "Temporary name");
        scene.SetEntityName(entity, "Cube");
        ASSERT_TRUE(history.CommitEdit(scene));
        EXPECT_FALSE(history.CanUndo());
        ASSERT_TRUE(history.Redo(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 5.0F);
        EXPECT_EQ(scene.GetEntityName(entity), "Cube");
    }

    TEST(EditHistoryTests, ForeignSceneCannotCommitOrCancelNameTransaction) {
        Scene scene;
        Scene foreignScene;
        EditHistory history;
        const Entity entity = scene.CreateEntity("Cube");
        const Entity foreignEntity = foreignScene.CreateEntity("Foreign");
        ASSERT_EQ(entity.GetHandle(), foreignEntity.GetHandle());
        ASSERT_TRUE(history.BeginEdit(scene, entity, scene.GetEntityName(entity)));
        scene.SetEntityName(entity, "Player");

        EXPECT_FALSE(history.CommitEdit(foreignScene));
        EXPECT_FALSE(history.CancelEdit(foreignScene));
        EXPECT_TRUE(history.HasActiveEdit());
        EXPECT_EQ(scene.GetEntityName(entity), "Player");
        EXPECT_EQ(foreignScene.GetEntityName(foreignEntity), "Foreign");
        ASSERT_TRUE(history.CancelEdit(scene));
        EXPECT_EQ(scene.GetEntityName(entity), "Cube");
        EXPECT_FALSE(history.HasActiveEdit());
        EXPECT_FALSE(history.CanUndo());
    }

    TEST(EditHistoryTests, DeletedNameTransactionCannotTouchReplacementAndClearAllowsReuse) {
        Scene scene;
        EditHistory history;
        const Entity entity = scene.CreateEntity("Cube");
        ASSERT_TRUE(history.BeginEdit(scene, entity, scene.GetEntityName(entity)));
        scene.SetEntityName(entity, "Player");
        ASSERT_TRUE(scene.DestroyEntity(entity));
        const Entity replacement = scene.CreateEntity("Replacement");

        EXPECT_FALSE(history.CommitEdit(scene));
        EXPECT_FALSE(history.CancelEdit(scene));
        EXPECT_TRUE(history.HasActiveEdit());
        EXPECT_EQ(scene.GetEntityName(replacement), "Replacement");
        history.Clear();
        EXPECT_FALSE(history.HasActiveEdit());
        ASSERT_TRUE(history.BeginEdit(scene, replacement, scene.GetEntityTransform(replacement)));
        scene.GetEntityTransform(replacement).Translation.x = 10.0F;
        ASSERT_TRUE(history.CommitEdit(scene));
        ASSERT_TRUE(history.Undo(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(replacement).Translation.x, 0.0F);
        EXPECT_EQ(scene.GetEntityName(replacement), "Replacement");
    }

    TEST(EditHistoryTests, ClearDiscardsNameTransactionWithoutRevertingName) {
        Scene scene;
        EditHistory history;
        const Entity entity = scene.CreateEntity("Cube");
        ApplyTranslation(scene, history, entity, 5.0F);
        ApplyName(scene, history, entity, "Player");
        ASSERT_TRUE(history.Undo(scene));
        ASSERT_TRUE(history.BeginEdit(scene, entity, scene.GetEntityName(entity)));
        scene.SetEntityName(entity, "Kept name");

        history.Clear();

        EXPECT_FALSE(history.HasActiveEdit());
        EXPECT_FALSE(history.CanUndo());
        EXPECT_FALSE(history.CanRedo());
        EXPECT_EQ(scene.GetEntityName(entity), "Kept name");
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 5.0F);
        EXPECT_FALSE(history.CommitEdit(scene));
        EXPECT_FALSE(history.CancelEdit(scene));
        ASSERT_TRUE(history.BeginEdit(scene, entity, scene.GetEntityName(entity)));
        scene.SetEntityName(entity, "Next name");
        ASSERT_TRUE(history.CommitEdit(scene));
        ASSERT_TRUE(history.Undo(scene));
        EXPECT_EQ(scene.GetEntityName(entity), "Kept name");
        EXPECT_FALSE(history.CanUndo());
    }

    TEST(EditHistoryTests, VisibilityUndoAndRedoPreserveEntityAndOtherComponents) {
        Scene scene;
        EditHistory history;
        const Entity entity = scene.CreateEntity("Cube");
        static_cast<void>(scene.AddComponent<MeshRendererComponent>(entity));
        scene.GetEntityTransform(entity).Translation.x = 5.0F;
        const UUID identity = scene.GetEntityUUID(entity);
        ApplyVisibility(scene, history, entity, false);

        EXPECT_FALSE(scene.GetComponent<MeshRendererComponent>(entity).IsVisible);
        ASSERT_TRUE(history.Undo(scene));
        EXPECT_TRUE(scene.GetComponent<MeshRendererComponent>(entity).IsVisible);
        EXPECT_FALSE(history.CanUndo());
        ASSERT_TRUE(history.Redo(scene));
        EXPECT_FALSE(scene.GetComponent<MeshRendererComponent>(entity).IsVisible);
        EXPECT_FALSE(history.CanRedo());
        EXPECT_TRUE(scene.IsValid(entity));
        EXPECT_EQ(scene.GetEntityUUID(entity), identity);
        EXPECT_EQ(scene.GetEntityName(entity), "Cube");
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 5.0F);
        EXPECT_FALSE(scene.GetComponent<MeshRendererComponent>(entity).MeshAsset.IsValid());
    }

    TEST(EditHistoryTests, AllThreeEditTypesShareChronologicalUndoOrder) {
        Scene scene;
        EditHistory history;
        const Entity entity = scene.CreateEntity("Cube");
        static_cast<void>(scene.AddComponent<MeshRendererComponent>(entity));
        ApplyTranslation(scene, history, entity, 5.0F);
        ApplyName(scene, history, entity, "Player");
        ApplyVisibility(scene, history, entity, false);

        ASSERT_TRUE(history.Undo(scene));
        EXPECT_TRUE(scene.GetComponent<MeshRendererComponent>(entity).IsVisible);
        EXPECT_EQ(scene.GetEntityName(entity), "Player");
        ASSERT_TRUE(history.Undo(scene));
        EXPECT_EQ(scene.GetEntityName(entity), "Cube");
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 5.0F);
        ASSERT_TRUE(history.Undo(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 0.0F);
        EXPECT_FALSE(history.CanUndo());

        ASSERT_TRUE(history.Redo(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 5.0F);
        ASSERT_TRUE(history.Redo(scene));
        EXPECT_EQ(scene.GetEntityName(entity), "Player");
        EXPECT_TRUE(scene.GetComponent<MeshRendererComponent>(entity).IsVisible);
        ASSERT_TRUE(history.Redo(scene));
        EXPECT_FALSE(scene.GetComponent<MeshRendererComponent>(entity).IsVisible);
        EXPECT_FALSE(history.CanRedo());
    }

    TEST(EditHistoryTests, UnchangedVisibilityPreservesNameRedoBranch) {
        Scene scene;
        EditHistory history;
        const Entity entity = scene.CreateEntity("Cube");
        static_cast<void>(scene.AddComponent<MeshRendererComponent>(entity));
        ApplyName(scene, history, entity, "Player");
        ASSERT_TRUE(history.Undo(scene));
        ApplyVisibility(scene, history, entity, true);

        EXPECT_FALSE(history.CanUndo());
        ASSERT_TRUE(history.Redo(scene));
        EXPECT_EQ(scene.GetEntityName(entity), "Player");
        EXPECT_TRUE(scene.GetComponent<MeshRendererComponent>(entity).IsVisible);
    }

    TEST(EditHistoryTests, NewVisibilityEditReplacesRedoBranchAndCanBeReplacedByNameEdit) {
        Scene scene;
        EditHistory history;
        const Entity entity = scene.CreateEntity("Cube");
        static_cast<void>(scene.AddComponent<MeshRendererComponent>(entity));
        ApplyTranslation(scene, history, entity, 5.0F);
        ASSERT_TRUE(history.Undo(scene));
        ApplyVisibility(scene, history, entity, false);
        EXPECT_FALSE(history.CanRedo());
        ASSERT_TRUE(history.Undo(scene));
        EXPECT_TRUE(scene.GetComponent<MeshRendererComponent>(entity).IsVisible);
        EXPECT_FALSE(history.CanUndo());
        ApplyName(scene, history, entity, "Player");

        EXPECT_FALSE(history.CanRedo());
        ASSERT_TRUE(history.Undo(scene));
        EXPECT_FALSE(history.CanUndo());
        EXPECT_EQ(scene.GetEntityName(entity), "Cube");
        EXPECT_TRUE(scene.GetComponent<MeshRendererComponent>(entity).IsVisible);
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(entity).Translation.x, 0.0F);
    }

    TEST(EditHistoryTests, VisibilityUndoRejectsMissingComponentWithoutMovingHistory) {
        Scene scene;
        EditHistory history;
        const Entity entity = scene.CreateEntity("Cube");
        static_cast<void>(scene.AddComponent<MeshRendererComponent>(entity));
        ApplyVisibility(scene, history, entity, false);
        ASSERT_TRUE(scene.RemoveComponent<MeshRendererComponent>(entity));

        EXPECT_FALSE(history.Undo(scene));
        EXPECT_TRUE(history.CanUndo());
        EXPECT_FALSE(history.CanRedo());
        EXPECT_TRUE(scene.IsValid(entity));
        EXPECT_FALSE(scene.HasComponent<MeshRendererComponent>(entity));
    }

    TEST(EditHistoryTests, VisibilityRedoRejectsMissingComponentWithoutMovingHistory) {
        Scene scene;
        EditHistory history;
        const Entity entity = scene.CreateEntity();
        static_cast<void>(scene.AddComponent<MeshRendererComponent>(entity));
        ApplyVisibility(scene, history, entity, false);
        ASSERT_TRUE(history.Undo(scene));
        ASSERT_TRUE(scene.RemoveComponent<MeshRendererComponent>(entity));

        EXPECT_FALSE(history.Redo(scene));
        EXPECT_FALSE(history.CanUndo());
        EXPECT_TRUE(history.CanRedo());
        EXPECT_FALSE(scene.HasComponent<MeshRendererComponent>(entity));
    }

    TEST(EditHistoryTests, VisibilityEditsRejectForeignSceneAndPreserveHistoryPosition) {
        Scene scene;
        Scene foreignScene;
        EditHistory history;
        const Entity entity = scene.CreateEntity();
        const Entity foreignEntity = foreignScene.CreateEntity();
        ASSERT_EQ(entity.GetHandle(), foreignEntity.GetHandle());
        static_cast<void>(scene.AddComponent<MeshRendererComponent>(entity));
        foreignScene.AddComponent<MeshRendererComponent>(foreignEntity).IsVisible = false;
        ApplyVisibility(scene, history, entity, false);

        EXPECT_FALSE(history.Undo(foreignScene));
        EXPECT_TRUE(history.CanUndo());
        EXPECT_FALSE(scene.GetComponent<MeshRendererComponent>(entity).IsVisible);
        EXPECT_FALSE(foreignScene.GetComponent<MeshRendererComponent>(foreignEntity).IsVisible);
        ASSERT_TRUE(history.Undo(scene));
        EXPECT_FALSE(history.Redo(foreignScene));
        EXPECT_TRUE(history.CanRedo());
        EXPECT_TRUE(scene.GetComponent<MeshRendererComponent>(entity).IsVisible);
        ASSERT_TRUE(history.Redo(scene));
        EXPECT_FALSE(scene.GetComponent<MeshRendererComponent>(entity).IsVisible);
    }

    TEST(EditHistoryTests, DeletedVisibilityTargetCannotChangeReplacementEntity) {
        Scene scene;
        EditHistory history;
        const Entity entity = scene.CreateEntity();
        const EntityTarget target = MakeTarget(scene, entity);
        static_cast<void>(scene.AddComponent<MeshRendererComponent>(entity));
        ApplyVisibility(scene, history, entity, false);
        ASSERT_TRUE(history.Undo(scene));
        ASSERT_TRUE(scene.DestroyEntity(entity));
        const Entity replacement = scene.CreateEntity();
        static_cast<void>(scene.AddComponent<MeshRendererComponent>(replacement));

        EXPECT_FALSE(history.Redo(scene));
        EXPECT_TRUE(scene.GetComponent<MeshRendererComponent>(replacement).IsVisible);
        history.Clear();
        history.RecordAppliedEdit(MeshVisibilityEdit{target, false, true});
        EXPECT_FALSE(history.Undo(scene));
        EXPECT_TRUE(scene.GetComponent<MeshRendererComponent>(replacement).IsVisible);
    }

    TEST(EditHistoryTests, MixedEditsUndoOnRecreatedEntityWithOriginalUUID) {
        Scene scene;
        EditHistory history;
        const Entity original = scene.CreateEntity("Cube");
        const UUID id = scene.GetEntityUUID(original);
        static_cast<void>(scene.AddComponent<MeshRendererComponent>(original));
        ApplyTranslation(scene, history, original, 5.0F);
        ApplyName(scene, history, original, "Player");
        ApplyVisibility(scene, history, original, false);
        ASSERT_TRUE(scene.DestroyEntity(original));
        const Entity restored = scene.CreateEntityWithUUID(id, "Player");
        scene.GetEntityTransform(restored).Translation.x = 5.0F;
        scene.AddComponent<MeshRendererComponent>(restored).IsVisible = false;

        ASSERT_TRUE(history.Undo(scene));
        EXPECT_TRUE(scene.GetComponent<MeshRendererComponent>(restored).IsVisible);
        ASSERT_TRUE(history.Undo(scene));
        EXPECT_EQ(scene.GetEntityName(restored), "Cube");
        ASSERT_TRUE(history.Undo(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(restored).Translation.x, 0.0F);
        EXPECT_FALSE(history.CanUndo());
        EXPECT_FALSE(original.IsValid());
        EXPECT_NE(restored.GetHandle(), original.GetHandle());
        ASSERT_TRUE(history.Redo(scene));
        ASSERT_TRUE(history.Redo(scene));
        ASSERT_TRUE(history.Redo(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(restored).Translation.x, 5.0F);
        EXPECT_EQ(scene.GetEntityName(restored), "Player");
        EXPECT_FALSE(scene.GetComponent<MeshRendererComponent>(restored).IsVisible);
    }

    TEST(EditHistoryTests, MixedEditsRedoOnEntityRecreatedAfterUndo) {
        Scene scene;
        EditHistory history;
        const Entity original = scene.CreateEntity("Cube");
        const UUID id = scene.GetEntityUUID(original);
        static_cast<void>(scene.AddComponent<MeshRendererComponent>(original));
        ApplyTranslation(scene, history, original, 5.0F);
        ApplyName(scene, history, original, "Player");
        ApplyVisibility(scene, history, original, false);
        ASSERT_TRUE(history.Undo(scene));
        ASSERT_TRUE(history.Undo(scene));
        ASSERT_TRUE(history.Undo(scene));
        ASSERT_TRUE(scene.DestroyEntity(original));
        const Entity restored = scene.CreateEntityWithUUID(id, "Cube");
        static_cast<void>(scene.AddComponent<MeshRendererComponent>(restored));

        ASSERT_TRUE(history.Redo(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(restored).Translation.x, 5.0F);
        ASSERT_TRUE(history.Redo(scene));
        EXPECT_EQ(scene.GetEntityName(restored), "Player");
        ASSERT_TRUE(history.Redo(scene));
        EXPECT_FALSE(scene.GetComponent<MeshRendererComponent>(restored).IsVisible);
        EXPECT_FALSE(history.CanRedo());
        EXPECT_FALSE(original.IsValid());
    }

    TEST(EditHistoryTests, MatchingUUIDInForeignSceneCannotApplyAnyEditType) {
        Scene scene;
        Scene foreignScene;
        EditHistory history;
        const Entity entity = scene.CreateEntity("Cube");
        const Entity foreign =
            foreignScene.CreateEntityWithUUID(scene.GetEntityUUID(entity), "Foreign");
        ASSERT_EQ(entity.GetHandle(), foreign.GetHandle());
        static_cast<void>(scene.AddComponent<MeshRendererComponent>(entity));
        static_cast<void>(foreignScene.AddComponent<MeshRendererComponent>(foreign));
        foreignScene.GetEntityTransform(foreign).Translation.x = 99.0F;
        ApplyTranslation(scene, history, entity, 5.0F);
        ApplyName(scene, history, entity, "Player");
        ApplyVisibility(scene, history, entity, false);

        for (int index = 0; index < 3; ++index) {
            EXPECT_FALSE(history.Undo(foreignScene));
            ASSERT_TRUE(history.Undo(scene));
        }
        EXPECT_FALSE(history.CanUndo());
        for (int index = 0; index < 3; ++index) {
            EXPECT_FALSE(history.Redo(foreignScene));
            ASSERT_TRUE(history.Redo(scene));
        }
        EXPECT_FALSE(history.CanRedo());
        EXPECT_EQ(foreignScene.GetEntityName(foreign), "Foreign");
        EXPECT_FLOAT_EQ(foreignScene.GetEntityTransform(foreign).Translation.x, 99.0F);
        EXPECT_TRUE(foreignScene.GetComponent<MeshRendererComponent>(foreign).IsVisible);
    }

    TEST(EditHistoryTests, BeginRejectsEntityFromDifferentSceneForNameAndTransform) {
        Scene scene;
        Scene foreignScene;
        EditHistory history;
        const Entity entity = foreignScene.CreateEntity("Foreign");
        const TransformComponent before = foreignScene.GetEntityTransform(entity);

        EXPECT_FALSE(history.BeginEdit(scene, entity, before));
        EXPECT_FALSE(history.HasActiveEdit());
        EXPECT_FALSE(history.BeginEdit(scene, entity, foreignScene.GetEntityName(entity)));
        EXPECT_FALSE(history.HasActiveEdit());
        EXPECT_FALSE(history.CanUndo());
        EXPECT_FALSE(history.CanRedo());
    }

    TEST(EditHistoryTests, TransformTransactionCanCommitRecreatedTarget) {
        Scene scene;
        EditHistory history;
        const Entity original = scene.CreateEntity();
        const UUID id = scene.GetEntityUUID(original);
        ASSERT_TRUE(history.BeginEdit(scene, original, scene.GetEntityTransform(original)));
        ASSERT_TRUE(scene.DestroyEntity(original));
        const Entity restored = scene.CreateEntityWithUUID(id);
        scene.GetEntityTransform(restored).Translation.x = 7.0F;

        ASSERT_TRUE(history.CommitEdit(scene));
        EXPECT_FALSE(history.HasActiveEdit());
        ASSERT_TRUE(history.Undo(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(restored).Translation.x, 0.0F);
        ASSERT_TRUE(history.Redo(scene));
        EXPECT_FLOAT_EQ(scene.GetEntityTransform(restored).Translation.x, 7.0F);
        EXPECT_FALSE(original.IsValid());
    }

    TEST(EditHistoryTests, NameTransactionCanCancelRecreatedTarget) {
        Scene scene;
        EditHistory history;
        const Entity original = scene.CreateEntity("Cube");
        const UUID id = scene.GetEntityUUID(original);
        ASSERT_TRUE(history.BeginEdit(scene, original, scene.GetEntityName(original)));
        ASSERT_TRUE(scene.DestroyEntity(original));
        const Entity restored = scene.CreateEntityWithUUID(id, "Player");

        ASSERT_TRUE(history.CancelEdit(scene));
        EXPECT_EQ(scene.GetEntityName(restored), "Cube");
        EXPECT_FALSE(history.HasActiveEdit());
        EXPECT_FALSE(history.CanUndo());
        EXPECT_FALSE(history.CanRedo());
        EXPECT_FALSE(original.IsValid());
    }

    TEST(EditHistoryTests, DefaultInvalidTargetFailsSafely) {
        Scene scene;
        EditHistory history;
        TransformEdit edit;
        edit.After.Translation.x = 1.0F;
        history.RecordAppliedEdit(edit);

        EXPECT_FALSE(history.Undo(scene));
        EXPECT_TRUE(history.CanUndo());
        EXPECT_FALSE(history.CanRedo());
    }
}
