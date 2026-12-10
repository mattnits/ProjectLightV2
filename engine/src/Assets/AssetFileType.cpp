#include "ProjectLight/Assets/AssetFileType.h"

#include <string>

namespace ProjectLight
{
    AssetFileType ClassifyAssetFile(const std::filesystem::path& path) {
        std::string extension = path.extension().string();
        for (char& character : extension) {
            if (character >= 'A' && character <= 'Z')
                character = static_cast<char>(character - 'A' + 'a');
        }

        if (extension == ".png" || extension == ".jpg" || extension == ".jpeg")
            return AssetFileType::Image;
        if (extension == ".obj" || extension == ".gltf" || extension == ".glb")
            return AssetFileType::Model;
        if (extension == ".vert" || extension == ".frag" || extension == ".glsl")
            return AssetFileType::Shader;
        return AssetFileType::Unknown;
    }
}
