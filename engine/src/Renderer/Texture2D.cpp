#include "ProjectLight/Renderer/Texture2D.h"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <glad/glad.h>
#include <limits>
#include <stdexcept>
#include <vector>

#include "ProjectLight/Assets/ImageData.h"

namespace ProjectLight
{

    namespace
    {
        GLenum ToOpenGLFormat(TextureFormat format) {
            if (format == TextureFormat::RGBA8) {
                return GL_RGBA8;
            }
            if (format == TextureFormat::SRGBA8) {
                return GL_SRGB8_ALPHA8;
            }
            throw std::invalid_argument("Unsupported texture format");
        }

        GLint ToOpenGLMinFilter(TextureFilter filter, bool mipmaps) {
            if (filter == TextureFilter::Nearest) {
                return mipmaps ? GL_NEAREST_MIPMAP_NEAREST : GL_NEAREST;
            }
            if (filter == TextureFilter::Linear) {
                return mipmaps ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR;
            }
            throw std::invalid_argument("Unsupported texture minification filter");
        }

        GLint ToOpenGLMagFilter(TextureFilter filter) {
            if (filter == TextureFilter::Nearest) {
                return GL_NEAREST;
            }
            if (filter == TextureFilter::Linear) {
                return GL_LINEAR;
            }
            throw std::invalid_argument("Unsupported texture magnification filter");
        }

        GLint ToOpenGLWrap(TextureWrap wrap) {
            if (wrap == TextureWrap::Repeat) {
                return GL_REPEAT;
            }
            if (wrap == TextureWrap::ClampToEdge) {
                return GL_CLAMP_TO_EDGE;
            }
            throw std::invalid_argument("Unsupported texture wrap mode");
        }
    }

    Texture2D::Texture2D(const ImageData& image, TextureSpecification specification)
        : m_Format(specification.Format) {
        if (image.Width == 0 || image.Height == 0) {
            throw std::invalid_argument("Texture dimensions must be positive");
        }

        GLint maxTextureSize{};
        glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxTextureSize);
        if (maxTextureSize <= 0) {
            throw std::runtime_error("Could not query maximum texture size");
        }
        if (image.Width > static_cast<std::uint32_t>(maxTextureSize) ||
            image.Height > static_cast<std::uint32_t>(maxTextureSize)) {
            throw std::length_error("Texture dimensions exceed the GPU limit");
        }

        const std::size_t rowBytes = static_cast<std::size_t>(image.Width) * 4;
        if (image.Height > std::numeric_limits<std::size_t>::max() / rowBytes ||
            image.Pixels.size() != rowBytes * image.Height) {
            throw std::invalid_argument("Texture requires exactly width * height * 4 RGBA bytes");
        }

        const GLenum internalFormat = ToOpenGLFormat(specification.Format);
        const GLint minFilter =
            ToOpenGLMinFilter(specification.MinFilter, specification.GenerateMipmaps);
        const GLint magFilter = ToOpenGLMagFilter(specification.MagFilter);
        const GLint wrapU = ToOpenGLWrap(specification.WrapU);
        const GLint wrapV = ToOpenGLWrap(specification.WrapV);

        const GLsizei levels =
            specification.GenerateMipmaps
                ? static_cast<GLsizei>(std::bit_width(std::max(image.Width, image.Height)))
                : 1;

        // ImageData starts at the top; OpenGL expects the first uploaded row at the bottom.
        std::vector<std::uint8_t> uploadPixels(image.Pixels.size());
        for (std::size_t row = 0; row < image.Height; ++row) {
            std::copy_n(image.Pixels.data() + row * rowBytes, rowBytes,
                        uploadPixels.data() + (image.Height - 1 - row) * rowBytes);
        }

        glCreateTextures(GL_TEXTURE_2D, 1, &m_RendererID);
        if (m_RendererID == 0) {
            throw std::runtime_error("Failed to create OpenGL texture");
        }

        const auto width = static_cast<GLsizei>(image.Width);
        const auto height = static_cast<GLsizei>(image.Height);
        glTextureStorage2D(m_RendererID, levels, internalFormat, width, height);
        glTextureSubImage2D(m_RendererID, 0, 0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE,
                            uploadPixels.data());

        if (specification.GenerateMipmaps) {
            glGenerateTextureMipmap(m_RendererID);
        }

        glTextureParameteri(m_RendererID, GL_TEXTURE_MIN_FILTER, minFilter);
        glTextureParameteri(m_RendererID, GL_TEXTURE_MAG_FILTER, magFilter);
        glTextureParameteri(m_RendererID, GL_TEXTURE_WRAP_S, wrapU);
        glTextureParameteri(m_RendererID, GL_TEXTURE_WRAP_T, wrapV);

        m_Width = image.Width;
        m_Height = image.Height;
    }

    Texture2D::~Texture2D() {
        if (m_RendererID != 0) {
            glDeleteTextures(1, &m_RendererID);
        }
    }

    void Texture2D::Bind(std::uint32_t unit) const {
        glBindTextureUnit(unit, m_RendererID);
    }

    std::uint32_t Texture2D::GetWidth() const {
        return m_Width;
    }

    std::uint32_t Texture2D::GetHeight() const {
        return m_Height;
    }

    TextureFormat Texture2D::GetFormat() const {
        return m_Format;
    }
}
