/**
 * @file Ball.hpp
 * @author Shodan
 * @brief Self-contained ball for BreakoutLayer
 * @version 0.1
 * @date 2026-08-16
 *
 * @copyright Copyright (c) 2026
 *
 */

#pragma once

#include "common/SpriteRenderable.hpp"

#include <Aello/Renderer/IPipeline.hpp>
#include <Aello/Renderer/UVRect.hpp>

#include <Aello_Physics/Components/Colliders.hpp>
#include <Aello_Physics/Components/RenderSync.hpp>
#include <Aello_Physics/Components/RigidBody.hpp>
#include <Aello_Physics/Components/Transform.hpp>
#include <Aello_Physics/ECS/Entity.hpp>
#include <Aello_Physics/PhysicsWorld.hpp>

#include <glm/glm.hpp>

namespace Aello::Breakout {

/// @brief The ball: owns its own sprite, physics entity, spin animation, and
///        paddle-bounce steering
/// @details Unlike Paddle/Brick (static colliders BreakoutLayer's world only
///          ever reads back through), the ball is actually simulated -
///          PhysicsWorld::integrate()/resolve() move it every step(). Its
///          sprite center therefore stays in sync via a RenderSync component
///          (see attachPhysics()) rather than an explicit per-frame write, so
///          this class - not BreakoutLayer - keeps its own IPipeline&
///          around (see mPipeline) purely to satisfy RenderSync::apply's
///          fixed `(const Transform&)` signature.
class Ball : public Aello::RSprite {
private:
    std::shared_ptr<IPipeline> mPipeline;
    Aello::Physics::Entity mEntity;
    float mSpeed;
    float mRotation = 0.0f;
    float mRotationSpeed = 0.0f;

public:
    /// @param pipeline The pipeline to build this ball's sprite against
    /// @param atlasAsset The packed atlas `uvRect` is drawn from
    /// @param uvRect The atlas region this ball is drawn with
    /// @param center World-space starting center of this ball
    /// @param size World-space width/height of this ball
    /// @param color This ball's tint
    /// @param speed Base speed used to scale reset()'s starting velocity and
    ///              bounceOffPaddle()'s steering
    Ball(std::shared_ptr<IPipeline> pipeline, std::shared_ptr<ITextureAtlasAsset> atlasAsset, const UVRect& uvRect,
         const glm::vec2& center, const glm::vec2& size, const glm::vec3& color, float speed);

    /// @brief Create this ball's physics entity (Transform/RigidBody/
    ///        AABBCollider/RenderSync) in `world`, at this ball's current
    ///        sprite center
    /// @param world The physics world to register this ball's collider in -
    ///              must outlive this ball
    /// @param colliderHalfExtents This ball's AABBCollider half-extents
    void attachPhysics(Aello::Physics::PhysicsWorld& world, const glm::vec3& colliderHalfExtents);

    /// @brief This ball's physics entity, valid once attachPhysics() has been
    ///        called
    Aello::Physics::Entity entity() const {
        return mEntity;
    }

    /// @brief Reposition just above the paddle with a fixed starting velocity/
    ///        spin, in both physics and this ball's own sprite
    /// @param world The same physics world passed to attachPhysics()
    /// @param paddleCenterX The paddle's current world-space x center
    /// @param paddleTopY The paddle's current world-space top edge y
    void reset(Aello::Physics::PhysicsWorld& world, float paddleCenterX, float paddleTopY);

    /// @brief Steer this ball's velocity/spin off a paddle hit, offset from
    ///        `paddleCenterX` by up to `paddleHalfWidth` - hitting the edge
    ///        sends the ball off at a sharper angle than hitting dead center
    /// @param world The same physics world passed to attachPhysics()
    /// @param paddleCenterX The paddle's current world-space x center
    /// @param paddleHalfWidth The paddle's current world-space half-width
    void bounceOffPaddle(Aello::Physics::PhysicsWorld& world, float paddleCenterX, float paddleHalfWidth);

    /// @brief Reverse this ball's spin direction - called on any bounce that
    ///        isn't a paddle hit (wall/ceiling/brick)
    void bounceOffSurface() {
        mRotationSpeed = -mRotationSpeed;
    }

    /// @brief Advance this ball's spin animation - independent of physics, so
    ///        called once per frame regardless of whether a step() happened
    /// @param pipeline This ball's own pipeline (see the constructor)
    /// @param deltaTime Seconds elapsed since the last update
    void updateRotation(IPipeline& pipeline, float deltaTime);

    /// @brief Whether this ball's bottom edge has fallen below `y` - a lost
    ///        ball, in world-space y
    bool isBelow(float y) const {
        return getCenter().y - getSize().y * 0.5f < y;
    }
};

} // namespace Aello::Breakout
