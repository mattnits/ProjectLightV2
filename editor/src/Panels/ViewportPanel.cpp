#include "ProjectLight/Editor/Panels/ViewportPanel.h"

#include <glm/vec4.hpp>
#include <imgui.h>

#include "ProjectLight/Editor/Widgets/CameraOrientationWidget.h"

namespace ProjectLight
{
    namespace
    {
        constexpr FramebufferSpecification InitialFramebufferSpecification{
            .Width = 1,
            .Height = 1,
            .EnablePicking = true,
        };
    }
    ViewportPanel::ViewportPanel()
        : m_Framebuffer(InitialFramebufferSpecification),
          m_ContentSize{InitialFramebufferSpecification.Width,
                        InitialFramebufferSpecification.Height} {}

    void ViewportPanel::OnImGuiRender(const glm::quat& cameraOrientation) {
        const bool isVisible = ImGui::Begin("Viewport");
        m_IsFocused = isVisible && ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
        m_IsHovered = false;
        m_NormalizedMousePosition.reset();
        m_ImageRegion.reset();

        if (isVisible) {
            if (ImGui::RadioButton("Translate", m_GizmoOperation == GizmoOperation::Translate)) {
                m_GizmoOperation = GizmoOperation::Translate;
            }
            ImGui::SameLine();
            if (ImGui::RadioButton("Rotate", m_GizmoOperation == GizmoOperation::Rotate)) {
                m_GizmoOperation = GizmoOperation::Rotate;
            }
            ImGui::SameLine();
            if (ImGui::RadioButton("Scale", m_GizmoOperation == GizmoOperation::Scale)) {
                m_GizmoOperation = GizmoOperation::Scale;
            }

            if (m_GizmoOperation == GizmoOperation::Scale) {
                ImGui::TextDisabled("Scale uses local axes");
            } else {
                if (ImGui::RadioButton("World", m_GizmoSpace == GizmoSpace::World)) {
                    m_GizmoSpace = GizmoSpace::World;
                }
                ImGui::SameLine();
                if (ImGui::RadioButton("Local", m_GizmoSpace == GizmoSpace::Local)) {
                    m_GizmoSpace = GizmoSpace::Local;
                }
            }

            const ImVec2 availableSize = ImGui::GetContentRegionAvail();
            const ImVec2 framebufferScale = ImGui::GetWindowViewport()->FramebufferScale;

            // 0.5F makes sure the framebuffer is the correct size by having the case round up or
            // down
            const int width = static_cast<int>(availableSize.x * framebufferScale.x + 0.5F);
            const int height = static_cast<int>(availableSize.y * framebufferScale.y + 0.5F);

            if (width > 0 && height > 0) {
                if (width != m_ContentSize.x || height != m_ContentSize.y) {
                    m_ContentSize = {width, height};
                    m_Framebuffer.Resize(width, height);
                }

                const ImTextureID textureID =
                    static_cast<ImTextureID>(m_Framebuffer.GetColorAttachmentRendererID());

                ImGui::Image(ImTextureRef{textureID}, availableSize, ImVec2{0.0F, 1.0F},
                             ImVec2{1.0F, 0.0F});
                m_IsHovered = ImGui::IsItemHovered();

                const ImVec2 imageMinimum = ImGui::GetItemRectMin();
                const ImVec2 imageMaximum = ImGui::GetItemRectMax();

                m_ImageRegion = ViewportImageRegion{
                    .Position = {imageMinimum.x, imageMinimum.y},
                    .Size = {imageMaximum.x - imageMinimum.x, imageMaximum.y - imageMinimum.y},
                    .DrawList = ImGui::GetWindowDrawList(),
                };

                DrawCameraOrientationWidget(*ImGui::GetWindowDrawList(), imageMinimum, imageMaximum,
                                            cameraOrientation);

                if (m_IsHovered) {
                    const ImVec2 mousePosition = ImGui::GetMousePos();
                    const float imageWidth = imageMaximum.x - imageMinimum.x;
                    const float imageHeight = imageMaximum.y - imageMinimum.y;

                    if (imageWidth > 0.0F && imageHeight > 0.0F) {
                        m_NormalizedMousePosition = {
                            (mousePosition.x - imageMinimum.x) / imageWidth,
                            (mousePosition.y - imageMinimum.y) / imageHeight,
                        };
                    }
                }
            }
        }

        ImGui::End();
    }

    void ViewportPanel::BeginRender() {
        m_Framebuffer.Bind();
        m_Framebuffer.SetPickingOutputEnabled(false);
        m_Framebuffer.Clear(glm::vec4{0.12F, 0.14F, 0.18F, 1.0F});
    }

    void ViewportPanel::EndRender() {
        Framebuffer::Unbind();
    }

    glm::ivec2 ViewportPanel::GetContentSize() const {
        return m_ContentSize;
    }

    bool ViewportPanel::IsFocused() const {
        return m_IsFocused;
    }

    bool ViewportPanel::IsHovered() const {
        return m_IsHovered;
    }

    std::optional<glm::vec2> ViewportPanel::GetNormalizedMousePosition() const {
        return m_NormalizedMousePosition;
    }

    void ViewportPanel::SetPickingOutputEnabled(bool enabled) {
        m_Framebuffer.SetPickingOutputEnabled(enabled);
    }

    std::uint32_t ViewportPanel::ReadPickingID(int x, int y) const {
        return m_Framebuffer.ReadPickingID(x, y);
    }

    std::optional<ViewportImageRegion> ViewportPanel::GetImageRegion() const {
        return m_ImageRegion;
    }

    GizmoOperation ViewportPanel::GetGizmoOperation() const {
        return m_GizmoOperation;
    }

    GizmoSpace ViewportPanel::GetGizmoSpace() const {
        return m_GizmoSpace;
    }

    void ViewportPanel::SetGizmoOperation(GizmoOperation operation) {
        m_GizmoOperation = operation;
    }
}
