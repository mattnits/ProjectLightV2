#pragma once

namespace ProjectLight
{
    enum class EditorMenuAction
    {
        None,
        NewScene,
        OpenScene,
        SaveScene,
        SaveSceneAs
    };

    [[nodiscard]] EditorMenuAction DrawEditorMenuBar(bool sceneDirty);
}
