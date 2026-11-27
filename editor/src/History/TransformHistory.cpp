#include "ProjectLight/Editor/History/TransformHistory.h"

#include "ProjectLight/Scene/Scene.h"

namespace ProjectLight
{
    bool TransformHistory::CanUndo() const {
        return !HasActiveEdit() && m_NextEditIndex > 0;
    }

    bool TransformHistory::CanRedo() const {
        return !HasActiveEdit() && m_NextEditIndex < m_Edits.size();
    }

    void TransformHistory::Clear() {
        m_ActiveEdit.reset();
        m_Edits.clear();
        m_NextEditIndex = 0;
    }

    void TransformHistory::RecordAppliedEdit(TransformEdit edit) {
        if (edit.Before.Translation == edit.After.Translation &&
            edit.Before.Rotation == edit.After.Rotation && edit.Before.Scale == edit.After.Scale) {
            return;
        }

        m_Edits.reserve(MaximumEdits + 1);
        m_Edits.resize(m_NextEditIndex);
        m_Edits.push_back(edit);

        if (m_Edits.size() > MaximumEdits) {
            m_Edits.erase(m_Edits.begin());
        }

        m_NextEditIndex = m_Edits.size();
    }

    bool TransformHistory::Undo(Scene& scene) {
        if (!CanUndo()) {
            return false;
        }
        const TransformEdit& edit = m_Edits[m_NextEditIndex - 1];
        if (!scene.IsValid(edit.Target)) {
            return false;
        }

        scene.GetEntityTransform(edit.Target) = edit.Before;
        --m_NextEditIndex;

        return true;
    }

    bool TransformHistory::Redo(Scene& scene) {
        if (!CanRedo()) {
            return false;
        }
        const TransformEdit& edit = m_Edits[m_NextEditIndex];
        if (!scene.IsValid(edit.Target)) {
            return false;
        }

        scene.GetEntityTransform(edit.Target) = edit.After;
        ++m_NextEditIndex;

        return true;
    }

    bool TransformHistory::HasActiveEdit() const {
        return m_ActiveEdit.has_value();
    }

    bool TransformHistory::BeginEdit(Entity entity, const TransformComponent& before) {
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

    bool TransformHistory::CommitEdit(Scene& scene) {
        if (!HasActiveEdit() || !scene.IsValid(m_ActiveEdit->Target)) {
            return false;
        }

        TransformEdit edit = *m_ActiveEdit;
        edit.After = scene.GetEntityTransform(edit.Target);
        RecordAppliedEdit(edit);

        m_ActiveEdit.reset();

        return true;
    }

    bool TransformHistory::CancelEdit(Scene& scene) {
        if (!HasActiveEdit() || !scene.IsValid(m_ActiveEdit->Target)) {
            return false;
        }

        scene.GetEntityTransform(m_ActiveEdit->Target) = m_ActiveEdit->Before;
        m_ActiveEdit.reset();

        return true;
    }
}
