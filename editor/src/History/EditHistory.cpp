#include "ProjectLight/Editor/History/EditHistory.h"

#include <type_traits>
#include <utility>
#include <variant>

#include "ProjectLight/Editor/History/DuplicateEntityEdit.h"
#include "ProjectLight/Editor/History/EntityTarget.h"
#include "ProjectLight/Scene/Components/MeshRendererComponent.h"
#include "ProjectLight/Scene/Scene.h"

namespace ProjectLight
{
    bool EditHistory::CanUndo() const {
        return !HasActiveEdit() && m_NextEditIndex > 0;
    }

    bool EditHistory::CanRedo() const {
        return !HasActiveEdit() && m_NextEditIndex < m_Edits.size();
    }

    void EditHistory::Clear() {
        m_ActiveEdit.reset();
        m_Edits.clear();
        m_NextEditIndex = 0;
    }

    void EditHistory::RecordAppliedEdit(EditorEdit edit) {
        if (IsUnchanged(edit)) {
            return;
        }

        m_Edits.reserve(MaximumEdits + 1);
        m_Edits.resize(m_NextEditIndex);
        m_Edits.push_back(std::move(edit));

        if (m_Edits.size() > MaximumEdits) {
            m_Edits.erase(m_Edits.begin());
        }

        m_NextEditIndex = m_Edits.size();
        ++m_ChangeRevision;
    }

    void EditHistory::RecordAppliedEdit(TransformEdit edit) {
        RecordAppliedEdit(EditorEdit{std::move(edit)});
    }

    Entity EditHistory::DuplicateEntity(Scene& scene, Entity source) {
        if (HasActiveEdit() || !scene.IsValid(source)) {
            return {};
        }

        const Entity duplicate = scene.DuplicateEntity(source);
        try {
            DuplicateEntityEdit edit{
                .Target =
                    EntityTarget{
                        .Owner = &scene,
                        .ID = scene.GetEntityUUID(duplicate),
                    },
                .Name = scene.GetEntityName(duplicate),
                .Transform = scene.GetEntityTransform(duplicate),
            };

            if (scene.HasComponent<MeshRendererComponent>(duplicate)) {
                edit.MeshRenderer = scene.GetComponent<MeshRendererComponent>(duplicate);
            }
            RecordAppliedEdit(EditorEdit{std::move(edit)});
        } catch (...) {
            static_cast<void>(scene.DestroyEntity(duplicate));
            throw;
        }

        return duplicate;
    }

    bool EditHistory::Undo(Scene& scene) {
        if (!CanUndo()) {
            return false;
        }
        if (!ApplyEdit(scene, m_Edits[m_NextEditIndex - 1], true)) {
            return false;
        }

        --m_NextEditIndex;
        ++m_ChangeRevision;
        return true;
    }

    bool EditHistory::Redo(Scene& scene) {
        if (!CanRedo()) {
            return false;
        }
        if (!ApplyEdit(scene, m_Edits[m_NextEditIndex], false)) {
            return false;
        }

        ++m_NextEditIndex;
        ++m_ChangeRevision;
        return true;
    }

    bool EditHistory::HasActiveEdit() const {
        return m_ActiveEdit.has_value();
    }

    std::uint64_t EditHistory::GetChangeRevision() const noexcept {
        return m_ChangeRevision;
    }

    bool EditHistory::BeginEdit(Scene& scene, Entity entity, const TransformComponent& before) {
        if (HasActiveEdit() || !scene.IsValid(entity)) {
            return false;
        }

        m_ActiveEdit = TransformEdit{
            .Target =
                EntityTarget{
                    .Owner = &scene,
                    .ID = scene.GetEntityUUID(entity),
                },
            .Before = before,
            .After = before,
        };

        return true;
    }

    bool EditHistory::BeginEdit(Scene& scene, Entity entity, const std::string& before) {
        if (HasActiveEdit() || !scene.IsValid(entity)) {
            return false;
        }

        m_ActiveEdit = NameEdit{
            .Target =
                EntityTarget{
                    .Owner = &scene,
                    .ID = scene.GetEntityUUID(entity),
                },
            .Before = before,
            .After = before,
        };

        return true;
    }

    bool EditHistory::CommitEdit(Scene& scene) {
        if (!HasActiveEdit()) {
            return false;
        }

        EditorEdit edit = *m_ActiveEdit;
        const bool captured = std::visit(
            [&scene](auto& value) {
                const Entity entity = value.Target.Resolve(scene);
                if (!scene.IsValid(entity)) {
                    return false;
                }

                using Edit = std::decay_t<decltype(value)>;
                if constexpr (std::is_same_v<Edit, TransformEdit>) {
                    value.After = scene.GetEntityTransform(entity);
                } else if constexpr (std::is_same_v<Edit, NameEdit>) {
                    value.After = scene.GetEntityName(entity);
                } else if constexpr (std::is_same_v<Edit, MeshVisibilityEdit>) {
                    if (!scene.HasComponent<MeshRendererComponent>(entity)) {
                        return false;
                    }
                    value.After = scene.GetComponent<MeshRendererComponent>(entity).IsVisible;
                } else {
                    return false;
                }

                return true;
            },
            edit);

        if (!captured) {
            return false;
        }

        RecordAppliedEdit(std::move(edit));
        m_ActiveEdit.reset();

        return true;
    }

    bool EditHistory::CancelEdit(Scene& scene) {
        if (!HasActiveEdit() || !ApplyEdit(scene, *m_ActiveEdit, true)) {
            return false;
        }

        m_ActiveEdit.reset();
        return true;
    }

    bool EditHistory::IsUnchanged(const EditorEdit& edit) {
        return std::visit(
            [](const auto& value) {
                using Edit = std::decay_t<decltype(value)>;

                if constexpr (std::is_same_v<Edit, DuplicateEntityEdit>) {
                    return false;
                } else if constexpr (std::is_same_v<Edit, TransformEdit>) {
                    return value.Before.Translation == value.After.Translation &&
                           value.Before.Rotation == value.After.Rotation &&
                           value.Before.Scale == value.After.Scale;
                } else {
                    return value.Before == value.After;
                }
            },
            edit);
    }

    bool EditHistory::ApplyEdit(Scene& scene, const EditorEdit& edit, bool useBefore) {
        return std::visit(
            [&scene, useBefore](const auto& value) {
                using Edit = std::decay_t<decltype(value)>;

                if constexpr (std::is_same_v<Edit, DuplicateEntityEdit>) {
                    return ApplyDuplicateEdit(scene, value, useBefore);
                } else {
                    const Entity entity = value.Target.Resolve(scene);
                    if (!scene.IsValid(entity)) {
                        return false;
                    }
                    if constexpr (std::is_same_v<Edit, TransformEdit>) {
                        scene.GetEntityTransform(entity) = useBefore ? value.Before : value.After;
                    } else if constexpr (std::is_same_v<Edit, NameEdit>) {
                        scene.SetEntityName(entity, useBefore ? value.Before : value.After);
                    } else {
                        if (!scene.HasComponent<MeshRendererComponent>(entity)) {
                            return false;
                        }
                        scene.GetComponent<MeshRendererComponent>(entity).IsVisible =
                            useBefore ? value.Before : value.After;
                    }

                    return true;
                }
            },
            edit);
    }

    bool EditHistory::ApplyDuplicateEdit(Scene& scene, const DuplicateEntityEdit& edit, bool undo) {
        if (edit.Target.Owner != &scene || !edit.Target.ID.IsValid()) {
            return false;
        }

        const Entity existing = edit.Target.Resolve(scene);
        if (undo) {
            if (!scene.IsValid(existing) || scene.GetChildCount(existing) != 0) {
                return false;
            }
            return scene.DestroyEntity(existing);
        }
        if (scene.IsValid(existing)) {
            return false;
        }

        const Entity restored = scene.CreateEntityWithUUID(edit.Target.ID, edit.Name);
        try {
            scene.GetEntityTransform(restored) = edit.Transform;
            if (edit.MeshRenderer) {
                static_cast<void>(
                    scene.AddComponent<MeshRendererComponent>(restored, *edit.MeshRenderer));
            }
        } catch (...) {
            static_cast<void>(scene.DestroyEntity(restored));
            throw;
        }

        return true;
    }
}
