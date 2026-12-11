#pragma once

#include <cstdint>

namespace ProjectLight
{
    struct ImageData;

    enum class TextureFormat
    {
        RGBA8,
        SRGBA8
    };

    enum class TextureFilter
    {
        Nearest,
        Linear
    };

    enum class TextureWrap
    {
        Repeat,
        ClampToEdge
    };

    struct TextureSpecification
    {
        TextureFormat Format{TextureFormat::RGBA8};
        TextureFilter MinFilter{TextureFilter::Linear};
        TextureFilter MagFilter{TextureFilter::Linear};
        TextureWrap WrapU{TextureWrap::Repeat};
        TextureWrap WrapV{TextureWrap::Repeat};
        bool GenerateMipmaps{false};
    };

    class Texture2D
    {
    public:
        explicit Texture2D(const ImageData& image, TextureSpecification specification = {});
        ~Texture2D();

        Texture2D(const Texture2D&) = delete;
        Texture2D& operator=(const Texture2D&) = delete;
        Texture2D(Texture2D&&) = delete;
        Texture2D& operator=(Texture2D&&) = delete;

        void Bind(std::uint32_t unit) const;

        [[nodiscard]] std::uint32_t GetWidth() const;
        [[nodiscard]] std::uint32_t GetHeight() const;
        [[nodiscard]] TextureFormat GetFormat() const;

    private:
        std::uint32_t m_RendererID{};
        std::uint32_t m_Width{};
        std::uint32_t m_Height{};
        TextureFormat m_Format{TextureFormat::RGBA8};
    };
}
