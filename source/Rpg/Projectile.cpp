/**
 * @file Projectile.cpp
 * @author Shodan
 * @brief Self-contained fired projectile for RpgLayer
 * @version 0.1
 * @date 2026-08-18
 *
 * @copyright Copyright (c) 2026
 *
 */

#include "Rpg/Projectile.hpp"

namespace Aello {

Projectile::Projectile(std::shared_ptr<IPipeline> pipeline, const glm::vec2& startPosition, const glm::vec2& velocity,
             const glm::vec2& size, const UVRect& uvRect, const glm::vec3& tint)
    : RSprite(std::move(pipeline), startPosition, size, nullptr, uvRect, tint), mVelocity(velocity) {}

bool Projectile::update(float deltaTime, IPipeline& pipeline, float maxRange) {
    glm::vec2 position = getCenter() + mVelocity * deltaTime;
    setCenter(pipeline, position);
    mTraveledDistance += glm::length(mVelocity) * deltaTime;
    return mTraveledDistance >= maxRange;
}

bool Projectile::checkHit(const glm::vec2& target, float hitRadius) const {
    return glm::distance(getCenter(), target) <= hitRadius;
}

} // namespace Aello
