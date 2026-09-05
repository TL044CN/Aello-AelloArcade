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

/// @brief A straight-line flying projectile sprite.
class Projectile : public Aello::RSprite {
private:
    glm::vec2 mVelocity;
    float mTraveledDistance = 0.0f;

public:
    /// @param pipeline Pipeline for rendering.
    /// @param startPosition Initial position.
    /// @param velocity Velocity per second.
    /// @param size Sprite size.
    /// @param uvRect Texture coordinates.
    /// @param tint Color tint.
    Projectile(std::shared_ptr<IPipeline> pipeline, const glm::vec2& startPosition, const glm::vec2& velocity,
               const glm::vec2& size, const UVRect& uvRect, const glm::vec3& tint);

    /// @brief Update projectile position.
    /// @return True once max range is reached.
    bool update(float deltaTime, IPipeline& pipeline, float maxRange);

    /// @brief Check if the projectile hit a target.
    bool checkHit(const glm::vec2& target, float hitRadius) const;
};

} // namespace Aello
