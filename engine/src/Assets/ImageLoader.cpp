#include "ProjectLight/Assets/ImageLoader.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "ProjectLight/Assets/AssetFileType.h"
#include "stb_image.h"

namespace ProjectLight
{
    namespace
    {
        constexpr std::uintmax_t MaxEncodedBytes = 128ULL * 1024ULL * 1024ULL;
        constexpr std::uint64_t MaxDecodedBytes = 256ULL * 1024ULL * 1024ULL;
        constexpr int MaxDimension = 16'384;

        std::string DecoderReason() {
            const char* reason = stbi_failure_reason();
            return reason != nullptr ? std::string{reason} : "unknown decoder error";
        }
    }

    std::optional<ImageData> LoadImageFile(const std::filesystem::path& filePath,
                                           std::string& error) {
        error.clear();

        if (ClassifyAssetFile(filePath) != AssetFileType::Image) {
            error = "Only PNG and JPEG images are supported";
            return std::nullopt;
        }

        std::error_code fileError;
        const std::uintmax_t fileSize = std::filesystem::file_size(filePath, fileError);
        if (fileError) {
            error = "Could not inspect image file: " + fileError.message();
            return std::nullopt;
        }
        if (fileSize == 0) {
            error = "Image file is empty";
            return std::nullopt;
        }
        if (fileSize > MaxEncodedBytes ||
            fileSize > static_cast<std::uintmax_t>(std::numeric_limits<int>::max())) {
            error = "Image file is too large";
            return std::nullopt;
        }

        std::ifstream input{filePath, std::ios::binary};
        if (!input) {
            error = "Could not open image file";
            return std::nullopt;
        }

        std::vector<stbi_uc> encoded(static_cast<std::size_t>(fileSize));
        if (!input.read(reinterpret_cast<char*>(encoded.data()),
                        static_cast<std::streamsize>(encoded.size()))) {
            error = "Could not read the complete image file";
            return std::nullopt;
        }

        const int encodedSize = static_cast<int>(encoded.size());
        int width = 0;
        int height = 0;
        int sourceChannels = 0;

        if (stbi_info_from_memory(encoded.data(), encodedSize, &width, &height, &sourceChannels) ==
            0) {
            error = "Could not inspect image data: " + DecoderReason();
            return std::nullopt;
        }

        if (width <= 0 || height <= 0 || width > MaxDimension || height > MaxDimension ||
            static_cast<std::uint64_t>(width) * static_cast<std::uint64_t>(height) >
                MaxDecodedBytes / 4U) {
            error = "Image dimensions exceed supported limits";
            return std::nullopt;
        }

        int decodedWidth = 0;
        int decodedHeight = 0;
        std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> decoded{
            stbi_load_from_memory(encoded.data(), encodedSize, &decodedWidth, &decodedHeight,
                                  &sourceChannels, STBI_rgb_alpha),
            &stbi_image_free};

        if (!decoded) {
            error = "Could not decode image: " + DecoderReason();
            return std::nullopt;
        }
        if (decodedWidth != width || decodedHeight != height) {
            error = "Decoded image dimensions changed unexpectedly";
            return std::nullopt;
        }

        const std::size_t pixelBytes =
            static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4U;

        ImageData image;
        image.Width = static_cast<std::uint32_t>(width);
        image.Height = static_cast<std::uint32_t>(height);
        image.Pixels.assign(decoded.get(), decoded.get() + pixelBytes);
        return std::optional<ImageData>{std::move(image)};
    }
}
