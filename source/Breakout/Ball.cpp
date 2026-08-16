/**
 * @file Ball.cpp
 * @author Shodan
 * @brief Self-contained ball for BreakoutLayer
 * @version 0.1
 * @date 2026-08-16
 *
 * @copyright Copyright (c) 2026
 *
 */

#include "Breakout/Ball.hpp"

#include <cmath>

namespace Aello::Breakout {

Ball::Ball(std::shared_ptr<IPipeline> pipeline, std::shared_ptr<ITextureAtlasAsset> atlasAsset, const UVRect& uvRect,
           const glm::vec2& center, const glm::vec2& size, const glm::vec3& color, float speed)
    : RSprite(pipeline, center, size, std::move(atlasAsset), uvRect, color), mPipeline(std::move(pipeline)),
      mSpeed(speed) {}

void Ball::attachPhysics(Aello::Physics::PhysicsWorld& world, const glm::vec3& colliderHalfExtents) {
    using namespace Aello::Physics;

    auto& registry = world.registry();
    mEntity = registry.create();
    registry.emplace<Transform>(mEntity, glm::vec3(getCenter(), 0.0f));

    RigidBody body;
    body.restitution = 1.0f;
    body.useGravity = false;
    registry.emplace<RigidBody>(mEntity, body);

    registry.emplace<AABBCollider>(mEntity, colliderHalfExtents);

    // Pushes this ball's sprite center to match its simulated Transform once
    // per PhysicsWorld::step() - see this class's own doc comment on why
    // mPipeline is kept around for exactly this callback.
    registry.emplace<RenderSync>(mEntity, RenderSync{[this](const Transform& transform) {
                                     setCenter(*mPipeline, glm::vec2(transform.position.x, transform.position.y));
                                 }});
}

void Ball::reset(Aello::Physics::PhysicsWorld& world, float paddleCenterX, float paddleTopY) {
    glm::vec2 center(paddleCenterX, paddleTopY + getSize().y);

    auto& registry = world.registry();
    registry.get<Aello::Physics::Transform>(mEntity).position = glm::vec3(center, 0.0f);
    registry.get<Aello::Physics::RigidBody>(mEntity).velocity = glm::vec3(mSpeed * 0.6f, mSpeed * 0.8f, 0.0f);

    mRotation = 0.0f;
    mRotationSpeed = 5.0f; // Initial rotation speed

    setCenter(*mPipeline, center);
}

void Ball::bounceOffPaddle(Aello::Physics::PhysicsWorld& world, float paddleCenterX, float paddleHalfWidth) {
    auto& registry = world.registry();
    auto& body = registry.get<Aello::Physics::RigidBody>(mEntity);
    float ballX = registry.get<Aello::Physics::Transform>(mEntity).position.x;

    float offset = (ballX - paddleCenterX) / paddleHalfWidth;
    body.velocity.x = offset * mSpeed * 0.8f;
    // resolve() picks whichever axis (x or y) has the shallowest overlap as
    // the bounce axis - a corner/edge paddle hit can pick x, leaving y
    // untouched (still falling). Without this, the ball could fall straight
    // through the paddle after such a hit.
    body.velocity.y = std::abs(body.velocity.y);
    mRotationSpeed = 5.0f + std::abs(offset) * 8.0f;
}

void Ball::updateRotation(IPipeline& pipeline, float deltaTime) {
    mRotation += mRotationSpeed * deltaTime;
    setRotation(pipeline, mRotation);
}

} // namespace Aello::Breakout
