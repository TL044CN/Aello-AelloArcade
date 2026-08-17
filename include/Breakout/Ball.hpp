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

#include <Aello/Renderer/Renderables/SpriteRenderable.hpp>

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

/// @brief The ball: owns its sprite, physics entity, spin, and bounce steering
/// @details Simulated (not static like Paddle/Brick), so its sprite center is
///          kept in sync via a RenderSync callback instead of an explicit
///          per-frame write - mPipeline is only kept around to give that
///          callback something to render through.
class Ball : public Aello::RSprite {
private:
    std::shared_ptr<IPipeline> mPipeline;
    Aello::Physics::Entity mEntity;
    float mSpeed;
    float mRotation = 0.0f;
    float mRotationSpeed = 0.0f;

public:
    /// @param speed Base speed for reset()'s launch velocity and
    ///              bounceOffPaddle()'s steering
    Ball(std::shared_ptr<IPipeline> pipeline, std::shared_ptr<ITextureAtlasAsset> atlasAsset, const UVRect& uvRect,
         const glm::vec2& center, const glm::vec2& size, const glm::vec3& color, float speed);

    /// @brief Register this ball's collider/rigidbody entity in `world`
    void attachPhysics(Aello::Physics::PhysicsWorld& world, const glm::vec3& colliderHalfExtents);

    Aello::Physics::Entity entity() const {
        return mEntity;
    }

    /// @brief Reposition just above the paddle with a fixed launch velocity/spin
    void reset(Aello::Physics::PhysicsWorld& world, float paddleCenterX, float paddleTopY);

    /// @brief Steer velocity/spin off a paddle hit, offset from `paddleCenterX`
    ///        by up to `paddleHalfWidth`
    void bounceOffPaddle(Aello::Physics::PhysicsWorld& world, float paddleCenterX, float paddleHalfWidth);

    /// @brief Reverse spin direction - for any bounce that isn't a paddle hit
    void bounceOffSurface() {
        mRotationSpeed = -mRotationSpeed;
    }

    void updateRotation(IPipeline& pipeline, float deltaTime);

    /// @brief Whether this ball's bottom edge has fallen below `y`
    bool isBelow(float y) const {
        return getCenter().y - getSize().y * 0.5f < y;
    }
};

} // namespace Aello::Breakout
