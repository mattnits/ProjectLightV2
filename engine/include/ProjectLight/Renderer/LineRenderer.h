#pragma once

#include <glm/mat4x4.hpp>
#include <vector>

#include "ProjectLight/Math/BoundingBox.h"
#include "ProjectLight/Renderer/LineSegment.h"
#include "ProjectLight/Renderer/Shader.h"
#include "ProjectLight/Renderer/VertexArray.h"
#include "ProjectLight/Renderer/VertexBuffer.h"

namespace ProjectLight
{
    class Renderer;

    class LineRenderer
    {
    public:
        LineRenderer();
        void AddLine(const LineSegment& line);
        void AddBoundingBox(const BoundingBox& bounds, const glm::mat4& worldMatrix,
                            const glm::vec3& color);
        void Flush(const Renderer& renderer, const glm::mat4& viewProjectionMatrix);

    private:
        Shader m_Shader;
        VertexBuffer m_VertexBuffer;
        VertexArray m_VertexArray;
        std::vector<LineSegment> m_PendingLines;
    };
}
