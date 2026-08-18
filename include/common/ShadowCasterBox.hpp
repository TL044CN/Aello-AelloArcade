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

/// @brief An axis-aligned, position-only 3D box extruded upward from the
///        ground plane (Z=0) - RpgLayer's shadow-caster geometry, drawn only
///        into the point-light shadow-cast pass
/// @details One vertex buffer is safely drawn through any of RpgLayer's (up
///          to 4) point shadow-cast pipelines, since they all share the same
///          position-only shaders/vertex layout, differing only in which
///          render target they're bound to. mPipeline is whichever pipeline
///          this box's GPU buffer lives under (create/update/destroy route
///          through it); onShadowPass() takes the pipeline to actually draw
///          through as an explicit parameter, since that's a different one
///          every call.
class RShadowCasterBox {
private:
    std::shared_ptr<IPipeline> mPipeline;
    std::unique_ptr<VertexBuffer> mVertexBuffer;
    glm::vec2 mCenter;
    glm::vec2 mFootprint;
    float mHeight;

public:
    /// @brief Construct a shadow-caster box
    /// @param pipeline Any one of RpgLayer's point shadow-cast pipelines -
    ///                 this box's vertex buffer is created against it, but
    ///                 (see this class's own doc comment) can be drawn
    ///                 through any of the others too
    /// @param center World-space (X/Y) center of the box's footprint
    /// @param footprint World-space width/depth of the box's footprint
    /// @param height World-space height, extruded from Z=0 upward
    RShadowCasterBox(std::shared_ptr<IPipeline> pipeline, const glm::vec2& center, const glm::vec2& footprint,
                     float height)
        : mPipeline(std::move(pipeline)), mCenter(center), mFootprint(footprint), mHeight(height) {}

    void onInit(IRenderer& renderer);
    void onDestroy(IRenderer& renderer);

    /// @brief Move this box to a new world-space (X/Y) center and re-upload
    ///        its vertex data - only the player's box ever needs this (NPCs/
    ///        crates are static, built once in onInit() and never touched
    ///        again)
    /// @param center The new world-space center
    void setCenter(const glm::vec2& center);

    /// @brief Draw this box's geometry into `shadowCastPipeline` - caller has
    ///        already bound it and pushed its faceViewProj/lightPosition push
    ///        constants
    /// @param shadowCastPipeline The (already-bound) point shadow-cast
    ///                           pipeline to draw through - need not be the
    ///                           same instance this box was constructed with
    void onShadowPass(IPipeline& shadowCastPipeline);
};

} // namespace Aello
