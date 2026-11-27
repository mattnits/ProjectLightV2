#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "ProjectLight/Editor/History/TransformEdit.h"

namespace ProjectLight
{
    class Scene;

    class TransformHistory
    {
    public:
        void RecordAppliedEdit(TransformEdit edit);

        [[nodiscard]] bool Undo(Scene& scene);
        [[nodiscard]] bool Redo(Scene& scene);

        [[nodiscard]] bool CanUndo() const;
        [[nodiscard]] bool CanRedo() const;

        void Clear();

        [[nodiscard]] bool BeginEdit(Entity entity, const TransformComponent& before);

        [[nodiscard]] bool CommitEdit(Scene& scene);
        [[nodiscard]] bool CancelEdit(Scene& scene);
        [[nodiscard]] bool HasActiveEdit() const;

    private:
        static constexpr std::size_t MaximumEdits = 100;

        std::vector<TransformEdit> m_Edits;
        std::size_t m_NextEditIndex = 0;
        std::optional<TransformEdit> m_ActiveEdit;
    };
}
