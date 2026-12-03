#pragma once

#include <cstdint>
#include <glm/vec4.hpp>

namespace ProjectLight
{
    struct FramebufferSpecification
    {
        int Width{1};
        int Height{1};
        bool EnablePicking{false};
    };

    // Owns OpenGL resources tied to the active context.
    // Instances must be destroyed before the window destroys that context.
    class Framebuffer
    {
    public:
        explicit Framebuffer(const FramebufferSpecification& specification);
        ~Framebuffer();

        // Delete default copy and move because Framebuffer owns OpenGL resources
        Framebuffer(const Framebuffer&) = delete;
        Framebuffer& operator=(const Framebuffer&) = delete;
        Framebuffer(Framebuffer&&) = delete;
        Framebuffer& operator=(Framebuffer&&) = delete;

        void Bind() const;
        static void Unbind();
        void Resize(int width, int height);
        void Clear(const glm::vec4& color) const;

        [[nodiscard]] std::uint32_t GetRendererID() const;
        [[nodiscard]] const FramebufferSpecification& GetSpecification() const;
        [[nodiscard]] std::uint32_t GetColorAttachmentRendererID() const;

        void SetPickingOutputEnabled(bool enabled) const;
        [[nodiscard]] std::uint32_t ReadPickingID(int x, int y) const;

    private:
        void CreateResources();
        void ReleaseResources();

        FramebufferSpecification m_Specification;
        std::uint32_t m_RendererID{};
        std::uint32_t m_ColorAttachmentRendererID{};
        std::uint32_t m_DepthAttachmentRendererID{};
        std::uint32_t m_PickingAttachmentRendererID{};
    };
}
