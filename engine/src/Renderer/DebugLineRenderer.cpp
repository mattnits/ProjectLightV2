#include "ProjectLight/Renderer/DebugLineRenderer.h"

#include <array>
#include <cstddef>
#include <filesystem>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>
#include <span>
#include <vector>

#include "ProjectLight/Renderer/Renderer.h"
#include "ProjectLight/Renderer/VertexLayout.h"

namespace ProjectLight
{
    namespace
    {
        struct DebugLineVertex
        {
            glm::vec3 Position;
            glm::vec3 Color;
        };

        const std::array<DebugLineVertex, 2> InitialVertices{
            DebugLineVertex{.Position = glm::vec3{0.0F}, .Color = glm::vec3{1.0F}},
            DebugLineVertex{.Position = glm::vec3{0.0F}, .Color = glm::vec3{1.0F}},
        };

        const std::filesystem::path DebugLineVertexShaderPath =
            std::filesystem::path{PROJECTLIGHT_ENGINE_SHADER_DIR} / "DebugLine.vert";

        const std::filesystem::path DebugLineFragmentShaderPath =
            std::filesystem::path{PROJECTLIGHT_ENGINE_SHADER_DIR} / "DebugLine.frag";

    }

    DebugLineRenderer::DebugLineRenderer()
        : m_Shader(Shader::FromFiles(DebugLineVertexShaderPath, DebugLineFragmentShaderPath)),
          m_VertexBuffer(std::as_bytes(std::span{InitialVertices}), BufferUsage::Dynamic) {
        const VertexLayout layout{
            .Stride = sizeof(DebugLineVertex),
            .Attributes =
                {
                    VertexAttribute{
                        .Location = 0,
                        .ComponentCount = 3,
                        .Offset = offsetof(DebugLineVertex, Position),
                    },
                    VertexAttribute{
                        .Location = 1,
                        .ComponentCount = 3,
                        .Offset = offsetof(DebugLineVertex, Color),
                    },
                },
        };

        m_VertexArray.SetVertexBuffer(m_VertexBuffer, layout);
    }

    void DebugLineRenderer::AddLine(const DebugLine& line) {
        m_PendingLines.push_back(line);
    }

    void DebugLineRenderer::AddBoundingBox(const BoundingBox& bounds, const glm::mat4& worldMatrix,
                                           const glm::vec3& color) {
        const glm::vec3& minimum = bounds.Minimum;
        const glm::vec3& maximum = bounds.Maximum;
        std::array<glm::vec3, 8> corners{
            glm::vec3{minimum.x, minimum.y, minimum.z}, glm::vec3{maximum.x, minimum.y, minimum.z},
            glm::vec3{maximum.x, minimum.y, maximum.z}, glm::vec3{minimum.x, minimum.y, maximum.z},
            glm::vec3{minimum.x, maximum.y, minimum.z}, glm::vec3{maximum.x, maximum.y, minimum.z},
            glm::vec3{maximum.x, maximum.y, maximum.z}, glm::vec3{minimum.x, maximum.y, maximum.z},
        };

        for (glm::vec3& corner : corners) {
            corner = glm::vec3{worldMatrix * glm::vec4{corner, 1.0F}};
        }

        const auto addEdge = [&](std::size_t start, std::size_t end) {
            AddLine({
                .Start = corners[start],
                .End = corners[end],
                .Color = color,
            });
        };

        for (std::size_t index = 0; index < 4; ++index) {
            const std::size_t next = (index + 1) % 4;

            addEdge(index, next);
            addEdge(index + 4, next + 4);
            addEdge(index, index + 4);
        }
    }

    void DebugLineRenderer::Flush(const Renderer& renderer, const glm::mat4& viewProjectionMatrix) {
        if (m_PendingLines.empty()) {
            return;
        }

        std::vector<DebugLineVertex> vertices;
        vertices.reserve(m_PendingLines.size() * 2);

        for (const DebugLine& line : m_PendingLines) {
            vertices.push_back({.Position = line.Start, .Color = line.Color});
            vertices.push_back({.Position = line.End, .Color = line.Color});
        }

        m_VertexBuffer.SetData(std::as_bytes(std::span{vertices}));
        m_Shader.SetMatrix4("u_ViewProjection", viewProjectionMatrix);
        renderer.Draw(m_Shader, m_VertexArray, PrimitiveTopology::Lines, vertices.size());

        m_PendingLines.clear();
    }

}
