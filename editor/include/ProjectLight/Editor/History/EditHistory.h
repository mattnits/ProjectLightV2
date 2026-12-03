#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "ProjectLight/Editor/History/EditorEdit.h"
#include "ProjectLight/Editor/History/TransformEdit.h"

namespace ProjectLight
{
    class Scene;

    class EditHistory
    {
    public:
        void RecordAppliedEdit(TransformEdit edit);
        void RecordAppliedEdit(EditorEdit edit);

        [[nodiscard]] bool Undo(Scene& scene);
        [[nodiscard]] bool Redo(Scene& scene);

        [[nodiscard]] bool CanUndo() const;
        [[nodiscard]] bool CanRedo() const;

        void Clear();

        [[nodiscard]] bool BeginEdit(Entity entity, const TransformComponent& before);
        [[nodiscard]] bool BeginEdit(Entity entity, const std::string& before);

        [[nodiscard]] bool CommitEdit(Scene& scene);
        [[nodiscard]] bool CancelEdit(Scene& scene);
        [[nodiscard]] bool HasActiveEdit() const;

    private:
        static constexpr std::size_t MaximumEdits = 100;
        std::vector<EditorEdit> m_Edits;
        std::size_t m_NextEditIndex = 0;
        std::optional<EditorEdit> m_ActiveEdit;

        [[nodiscard]] static bool IsUnchanged(const EditorEdit& edit);
        [[nodiscard]] static bool ApplyEdit(Scene& scene, const EditorEdit& edit, bool useBefore);
    };
}
