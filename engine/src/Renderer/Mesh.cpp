#include "ProjectLight/Renderer/Mesh.h"

#include <cstddef>
#include <cstdint>
#include <glm/common.hpp>
#include <span>
#include <stdexcept>

#include "ProjectLight/Renderer/VertexLayout.h"

namespace ProjectLight
{
    namespace
    {
        std::span<const std::byte> GetValidatedVertexBytes(const MeshData& data) {
            if (data.Vertices.empty()) {
                throw std::invalid_argument("Mesh requires at least one vertex");
            }
            if (data.Indices.empty()) {
                throw std::invalid_argument("Mesh requires at least one index");
            }
            if (data.Indices.size() % 3 != 0) {
                throw std::invalid_argument("Mesh index count must form complete triangles");
            }
            for (const std::uint32_t index : data.Indices) {
                if (index >= data.Vertices.size()) {
                    throw std::out_of_range("Mesh index refers to a missing vertex");
                }
            }

            return std::as_bytes(std::span{data.Vertices});
        }
    }

    Mesh::Mesh(const MeshData& data)
        : m_VertexBuffer(GetValidatedVertexBytes(data)), m_IndexBuffer(data.Indices) {
        m_Bounds.Minimum = data.Vertices.front().Position;
        m_Bounds.Maximum = data.Vertices.front().Position;
        for (const MeshVertex& vertex : data.Vertices) {
            m_Bounds.Minimum = glm::min(m_Bounds.Minimum, vertex.Position);
            m_Bounds.Maximum = glm::max(m_Bounds.Maximum, vertex.Position);
        }
        const VertexLayout layout{
            .Stride = sizeof(MeshVertex),
            .Attributes =
                {
                    VertexAttribute{
                        .Location = 0,
                        .ComponentCount = 3,
                        .Offset = offsetof(MeshVertex, Position),
                    },
                    VertexAttribute{
                        .Location = 1,
                        .ComponentCount = 3,
                        .Offset = offsetof(MeshVertex, Color),
                    },
                },
        };

        m_VertexArray.SetVertexBuffer(m_VertexBuffer, layout);
        m_VertexArray.SetIndexBuffer(m_IndexBuffer);
    }

    const VertexArray& Mesh::GetVertexArray() const {
        return m_VertexArray;
    }

    const BoundingBox& Mesh::GetBounds() const {
        return m_Bounds;
    }
}
