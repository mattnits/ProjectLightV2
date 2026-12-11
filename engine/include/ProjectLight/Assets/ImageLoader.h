#pragma once

#include <filesystem>
#include <optional>
#include <string>

#include "ProjectLight/Assets/ImageData.h"

namespace ProjectLight
{
    [[nodiscard]] std::optional<ImageData> LoadImageFile(const std::filesystem::path& filePath,
                                                         std::string& error);
}
