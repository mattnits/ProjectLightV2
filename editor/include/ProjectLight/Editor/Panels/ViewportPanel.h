#pragma once

#include <cstdint>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec2.hpp>
#include <optional>

#include "ProjectLight/Renderer/Framebuffer.h"

struct ImDrawList;

namespace ProjectLight
{

    struct ViewportImageRegion
    {
        glm::vec2 Position;
        glm::vec2 Size;
        ImDrawList* DrawList = nullptr;
    };

    class ViewportPanel
    {
    public:
        ViewportPanel();

        void BeginRender();
        void EndRender();
        void OnImGuiRender(const glm::quat& cameraOrientation);

        [[nodiscard]] glm::ivec2 GetContentSize() const;
        [[nodiscard]] bool IsFocused() const;
        [[nodiscard]] bool IsHovered() const;
        [[nodiscard]] std::optional<glm::vec2> GetNormalizedMousePosition() const;
        [[nodiscard]] std::uint32_t ReadPickingID(int x, int y) const;
        [[nodiscard]] std::optional<ViewportImageRegion> GetImageRegion() const;

        void SetPickingOutputEnabled(bool enabled);

    private:
        Framebuffer m_Framebuffer;
        glm::ivec2 m_ContentSize;
        bool m_IsFocused = false;
        bool m_IsHovered = false;
        std::optional<glm::vec2> m_NormalizedMousePosition;
        std::optional<ViewportImageRegion> m_ImageRegion;
    };
}
