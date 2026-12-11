#pragma once

#include <filesystem>
#include <optional>

namespace ProjectLight
{
    void DrawEditorFooterBar(const std::optional<std::filesystem::path>& scenePath,
                             bool sceneDirty);
}
