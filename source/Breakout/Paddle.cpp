/**
 * @file Paddle.cpp
 * @author Shodan
 * @brief Self-contained player paddle for BreakoutLayer
 * @version 0.1
 * @date 2026-08-16
 *
 * @copyright Copyright (c) 2026
 *
 */

#include "Breakout/Paddle.hpp"

#include <glm/glm.hpp>

namespace Aello::Breakout {

Paddle::Paddle(std::shared_ptr<IPipeline> pipeline, std::shared_ptr<ITextureAtlasAsset> atlasAsset,
               const UVRect& uvRect, const glm::vec2& center, const glm::vec2& size, const glm::vec3& color,
               float speed, float worldWidth)
    : RSprite(std::move(pipeline), center, size, std::move(atlasAsset), uvRect, color), mSpeed(speed),
      mWorldWidth(worldWidth), mY(center.y) {}

Aello::Physics::Entity Paddle::entity() const {
    return mEntity;
}

void Paddle::setMovingLeft(bool held) {
    mMovingLeft = held;
}

void Paddle::setMovingRight(bool held) {
    mMovingRight = held;
}

float Paddle::centerX() const {
    return getCenter().x;
}

float Paddle::halfWidth() const {
    return getSize().x * 0.5f;
}

float Paddle::topY() const {
    return getCenter().y + getSize().y * 0.5f;
}

void Paddle::attachPhysics(Aello::Physics::PhysicsWorld& world, const glm::vec3& colliderHalfExtents) {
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
}

void Paddle::update(float deltaTime, IPipeline& pipeline, Aello::Physics::PhysicsWorld& world) {
    float x = centerX() + (static_cast<float>(mMovingRight) - static_cast<float>(mMovingLeft)) * mSpeed * deltaTime;
    x = glm::clamp(x, halfWidth(), mWorldWidth - halfWidth());

    setCenter(pipeline, glm::vec2(x, mY));

    // Must run before PhysicsWorld::step(), or detect() sees a stale position.
    world.registry().get<Aello::Physics::Transform>(mEntity).position = glm::vec3(x, mY, 0.0f);
}

void Paddle::reset(IPipeline& pipeline, Aello::Physics::PhysicsWorld& world, float centerX) {
    setCenter(pipeline, glm::vec2(centerX, mY));
    world.registry().get<Aello::Physics::Transform>(mEntity).position = glm::vec3(centerX, mY, 0.0f);
}

} // namespace Aello::Breakout
