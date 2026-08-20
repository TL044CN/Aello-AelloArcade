/**
 * @file ShadowCasterBox.cpp
 * @author Shodan
 * @brief An invisible, position-only 3D box - RpgLayer's shadow-caster geometry
 * @version 0.1
 * @date 2026-08-14
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "common/ShadowCasterBox.hpp"

#include <Aello/Core/Exceptions.hpp>
#include <Aello/Renderer/IRenderer.hpp>

#include <cmath>
#include <cstdint>
#include <vector>

namespace Aello {

namespace {

/// @brief Builds an axis-aligned box's 36 (non-indexed triangle-list, 6
///        faces x 2 triangles x 3 verts) position-only vertices
std::vector<glm::vec3> buildBoxVertices(const glm::vec2& center, const glm::vec2& footprint, float height) {
    glm::vec3 boxCenter(center.x, center.y, height * 0.5f);
    glm::vec3 halfExtents(footprint.x * 0.5f, footprint.y * 0.5f, height * 0.5f);

    glm::vec3 normals[6] = {
        {1.0f, 0.0f, 0.0f},  {-1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f},
        {0.0f, -1.0f, 0.0f}, {0.0f, 0.0f, 1.0f},  {0.0f, 0.0f, -1.0f},
    };

    std::vector<glm::vec3> vertices;
    vertices.reserve(36);

    for (const auto& normal : normals) {
        glm::vec3 worldUp = (std::abs(normal.z) > 0.99f) ? glm::vec3(0.0f, 1.0f, 0.0f) : glm::vec3(0.0f, 0.0f, 1.0f);
        glm::vec3 right = glm::normalize(glm::cross(worldUp, normal));
        glm::vec3 up = glm::cross(normal, right);

        auto scale = [&halfExtents](const glm::vec3& axis) {
            return glm::vec3(axis.x * halfExtents.x, axis.y * halfExtents.y, axis.z * halfExtents.z);
        };

        glm::vec3 faceOrigin = boxCenter + scale(normal) - scale(right) - scale(up);
        glm::vec3 rightEdge = scale(right) * 2.0f;
        glm::vec3 upEdge = scale(up) * 2.0f;

        glm::vec3 bottomLeft = faceOrigin;
        glm::vec3 topLeft = faceOrigin + upEdge;
        glm::vec3 topRight = faceOrigin + rightEdge + upEdge;
        glm::vec3 bottomRight = faceOrigin + rightEdge;

        vertices.insert(vertices.end(), {bottomLeft, topLeft, topRight, bottomLeft, topRight, bottomRight});
    }

    return vertices;
}

} // namespace

void RShadowCasterBox::onInit(IRenderer& /*renderer*/) {
    mVertexBuffer = mPipeline->createVertexBuffer(36, BufferUsage::Dynamic);
    if (not mVertexBuffer) {
        throw Exceptions::PipelineException("Failed to create shadow-caster box vertex buffer");
    }

    for (const auto& position : buildBoxVertices(mCenter, mFootprint, mHeight)) {
        auto element = mVertexBuffer->createElement();
        element.setName("input.position", position);
    }

    mPipeline->uploadVertexBuffer(mVertexBuffer);
}

void RShadowCasterBox::onDestroy(IRenderer& /*renderer*/) {
    if (not mVertexBuffer) return;
    mPipeline->destroyVertexBuffer(mVertexBuffer);
}

void RShadowCasterBox::setCenter(const glm::vec2& center) {
    mCenter = center;
    auto vertices = buildBoxVertices(mCenter, mFootprint, mHeight);
    for (uint32_t i = 0; i < vertices.size(); ++i) {
        auto element = mVertexBuffer->getElement(i);
        element.setName("input.position", vertices[i]);
    }
    mPipeline->updateVertexBuffer(mVertexBuffer);
}

void RShadowCasterBox::onShadowPass(IPipeline& shadowCastPipeline) {
    shadowCastPipeline.pushObjectConstants(glm::mat4(1.0f));
    shadowCastPipeline.draw(mVertexBuffer);
}

} // namespace Aello
