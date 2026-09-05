/**
 * @file ShadowCasterBox.hpp
 * @author Shodan
 * @brief An invisible, position-only 3D box - RpgLayer's shadow-caster geometry
 * @version 0.1
 * @date 2026-08-14
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include <Aello/Renderer/IPipeline.hpp>
#include <Aello/Renderer/VertexBuffer.hpp>

#include <glm/glm.hpp>

#include <memory>

namespace Aello {

class IRenderer;

/// @brief An invisible position-only box for shadow casting.
class RShadowCasterBox {
private:
    std::shared_ptr<IPipeline> mPipeline;
    std::unique_ptr<VertexBuffer> mVertexBuffer;
    glm::vec2 mCenter;
    glm::vec2 mFootprint;
    float mHeight;

public:
    /// @brief Construct a shadow-caster box.
    /// @param pipeline Shadow-cast pipeline for the vertex buffer.
    /// @param center World-space center of the box footprint.
    /// @param footprint World-space width and depth.
    /// @param height World-space height from Z=0 upward.
    RShadowCasterBox(std::shared_ptr<IPipeline> pipeline, const glm::vec2& center, const glm::vec2& footprint,
                     float height)
        : mPipeline(std::move(pipeline)), mCenter(center), mFootprint(footprint), mHeight(height) {}

    /// @brief Initialize the box on the GPU.
    void onInit(IRenderer& renderer);

    /// @brief Clean up GPU resources.
    void onDestroy(IRenderer& renderer);

    /// @brief Move the box to a new position and update vertex data.
    /// @param center New world-space center.
    void setCenter(const glm::vec2& center);

    /// @brief Draw the box to the shadow-cast pipeline.
    /// @param shadowCastPipeline Pipeline to draw through.
    void onShadowPass(IPipeline& shadowCastPipeline);
};

} // namespace Aello
