#include "ProjectLight/Editor/History/EditHistory.h"

#include <type_traits>
#include <utility>
#include <variant>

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
    }

    void EditHistory::RecordAppliedEdit(TransformEdit edit) {
        RecordAppliedEdit(EditorEdit{std::move(edit)});
    }

    bool EditHistory::Undo(Scene& scene) {
        if (!CanUndo()) {
            return false;
        }
        if (!ApplyEdit(scene, m_Edits[m_NextEditIndex - 1], true)) {
            return false;
        }

        --m_NextEditIndex;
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
        return true;
    }

    bool EditHistory::HasActiveEdit() const {
        return m_ActiveEdit.has_value();
    }

    bool EditHistory::BeginEdit(Entity entity, const TransformComponent& before) {
        if (HasActiveEdit() || !entity.IsValid()) {
            return false;
        }

        m_ActiveEdit = TransformEdit{
            .Target = entity,
            .Before = before,
            .After = before,
        };

        return true;
    }

    bool EditHistory::BeginEdit(Entity entity, const std::string& before) {
        if (HasActiveEdit() || !entity.IsValid()) {
            return false;
        }

        m_ActiveEdit = NameEdit{
            .Target = entity,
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
                if (!scene.IsValid(value.Target)) {
                    return false;
                }

                using Edit = std::decay_t<decltype(value)>;
                if constexpr (std::is_same_v<Edit, TransformEdit>) {
                    value.After = scene.GetEntityTransform(value.Target);
                } else if constexpr (std::is_same_v<Edit, NameEdit>) {
                    value.After = scene.GetEntityName(value.Target);
                } else {
                    if (!scene.HasComponent<MeshRendererComponent>(value.Target)) {
                        return false;
                    }

                    value.After = scene.GetComponent<MeshRendererComponent>(value.Target).IsVisible;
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

                if constexpr (std::is_same_v<Edit, TransformEdit>) {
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
                if (!scene.IsValid(value.Target)) {
                    return false;
                }

                using Edit = std::decay_t<decltype(value)>;
                if constexpr (std::is_same_v<Edit, TransformEdit>) {
                    scene.GetEntityTransform(value.Target) = useBefore ? value.Before : value.After;
                } else if constexpr (std::is_same_v<Edit, NameEdit>) {
                    scene.SetEntityName(value.Target, useBefore ? value.Before : value.After);
                } else {
                    if (!scene.HasComponent<MeshRendererComponent>(value.Target)) {
                        return false;
                    }

                    scene.GetComponent<MeshRendererComponent>(value.Target).IsVisible =
                        useBefore ? value.Before : value.After;
                }

                return true;
            },
            edit);
    }
}
