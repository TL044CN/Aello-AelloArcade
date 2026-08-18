/**
 * @file Brick.cpp
 * @author Shodan
 * @brief Self-contained destructible brick for BreakoutLayer
 * @version 0.1
 * @date 2026-08-16
 *
 * @copyright Copyright (c) 2026
 *
 */

#include "Breakout/Brick.hpp"

namespace Aello::Breakout {

Brick::Brick(std::shared_ptr<IPipeline> pipeline, std::shared_ptr<ITextureAtlasAsset> atlasAsset,
             std::vector<UVRect> stateUVs, const glm::vec2& center, const glm::vec2& size, const glm::vec3& baseColor,
             uint8_t maxHits)
    : RSprite(std::move(pipeline), center, size, std::move(atlasAsset), stateUVs[0], baseColor),
    mStateUVs(std::move(stateUVs)), mMaxHits(maxHits), mCurrentHits(maxHits), mBaseColor(baseColor) {}

Aello::Physics::Entity Brick::entity() const {
    return mEntity;
}

uint8_t Brick::maxHits() const {
    return mMaxHits;
}

uint8_t Brick::currentHits() const {
    return mCurrentHits;
}

bool Brick::isAlive() const {
    return mCurrentHits > 0;
}

const glm::vec3& Brick::baseColor() const {
    return mBaseColor;
}

void Brick::setOnBreak(std::function<void(Brick&)> callback) {
    mOnBreakCallback = std::move(callback);
}

void Brick::attachPhysics(Aello::Physics::PhysicsWorld& world, const glm::vec3& colliderHalfExtents) {
    using namespace Aello::Physics;

    auto& registry = world.registry();
    mEntity = registry.create();
    registry.emplace<Transform>(mEntity, glm::vec3(getCenter(), 0.0f));

    RigidBody body;
    body.inverseMass = 0.0f;
    body.restitution = 1.0f;
    body.useGravity = false;
    registry.emplace<RigidBody>(mEntity, body);

    registry.emplace<AABBCollider>(mEntity, colliderHalfExtents);
    registry.emplace<BrickRef>(mEntity, BrickRef{this});
}

bool Brick::onHit(IPipeline& pipeline, Aello::Physics::PhysicsWorld& world) {
    if (mCurrentHits == 0) {
        return false;
    }

    --mCurrentHits;

    if (mCurrentHits == 0) {
        world.registry().remove<Aello::Physics::AABBCollider>(mEntity);
        if (mOnBreakCallback) {
            mOnBreakCallback(*this);
        }
        return true;
    }

    float fraction = static_cast<float>(mMaxHits - mCurrentHits) / static_cast<float>(mMaxHits) * (mStateUVs.size());
    size_t new_index = std::clamp(static_cast<size_t>(std::round(fraction)), size_t(0), mStateUVs.size() - 1);
    setFrame(pipeline, mStateUVs[new_index]);
    return false;
}

void Brick::reset(IPipeline& pipeline, Aello::Physics::PhysicsWorld& world, const glm::vec3& colliderHalfExtents) {
    mCurrentHits = mMaxHits;
    world.registry().emplace<Aello::Physics::AABBCollider>(mEntity, colliderHalfExtents);
    setFrame(pipeline, mStateUVs[0]);
}

} // namespace Aello::Breakout
