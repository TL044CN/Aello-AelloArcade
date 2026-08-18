/**
 * @file Projectile.hpp
 * @author Shodan
 * @brief Self-contained fired projectile for RpgLayer
 * @version 0.1
 * @date 2026-08-18
 *
 * @copyright Copyright (c) 2026
 *
 */

#pragma once

#include <Aello/Renderer/Renderables/SpriteRenderable.hpp>

#include <Aello/Renderer/IPipeline.hpp>
#include <Aello/Renderer/UVRect.hpp>

#include <glm/glm.hpp>

namespace Aello {

/// @brief A straight-line flying projectile: advances by velocity each frame
///        and reports when it should be removed (out of range or a hit)
class Projectile : public Aello::RSprite {
private:
    glm::vec2 mVelocity;
    float mTraveledDistance = 0.0f;

public:
    /// @details Always constructs with a null atlas: RSprite::onInit()
    ///          otherwise rewrites the shared pipeline's one texture
    ///          descriptor mid-game, corrupting any in-flight frame still
    ///          using it. `uvRect`/`tint` still come from the caller.
    Projectile(std::shared_ptr<IPipeline> pipeline, const glm::vec2& startPosition, const glm::vec2& velocity,
               const glm::vec2& size, const UVRect& uvRect, const glm::vec3& tint);

    /// @return True once traveled maxRange and should be removed
    bool update(float deltaTime, IPipeline& pipeline, float maxRange);

    bool checkHit(const glm::vec2& target, float hitRadius) const;
};

} // namespace Aello
