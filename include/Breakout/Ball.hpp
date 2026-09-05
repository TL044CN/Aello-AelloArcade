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

#include <Aello/ECS/Entity.hpp>
#include <Aello/ECS/Transform.hpp>
#include <Aello/Renderer/IPipeline.hpp>
#include <Aello/Renderer/UVRect.hpp>

#include <Aello_Physics/Components/Colliders.hpp>
#include <Aello_Physics/Components/RenderSync.hpp>
#include <Aello_Physics/Components/RigidBody.hpp>
#include <Aello_Physics/PhysicsWorld.hpp>

#include <glm/glm.hpp>

namespace Aello::Breakout {

/// @brief The ball sprite and physics entity.
class Ball : public Aello::RSprite {
private:
    std::shared_ptr<IPipeline> mPipeline;
    Aello::Entity mEntity;
    float mSpeed;
    float mRotation = 0.0f;
    float mRotationSpeed = 0.0f;

public:
    /// @param speed Base speed for launches and paddle bounces.
    Ball(std::shared_ptr<IPipeline> pipeline, std::shared_ptr<ITextureAtlasAsset> atlasAsset, const UVRect& uvRect,
         const glm::vec2& center, const glm::vec2& size, const glm::vec3& color, float speed);

    /// @brief Register the ball's physics entity.
    void attachPhysics(Aello::Physics::PhysicsWorld& world, const glm::vec3& colliderHalfExtents);

    Aello::Entity entity() const;

    /// @brief Reset the ball position and velocity.
    void reset(Aello::Physics::PhysicsWorld& world, float paddleCenterX, float paddleTopY);

    /// @brief Change velocity and spin after a paddle hit.
    void bounceOffPaddle(Aello::Physics::PhysicsWorld& world, float paddleCenterX, float paddleHalfWidth);

    /// @brief Reverse spin direction.
    void bounceOffSurface();

    /// @brief Update rotation based on spin speed.
    void updateRotation(IPipeline& pipeline, float deltaTime);

    /// @brief Check if the ball has fallen below a height.
    bool isBelow(float y) const;
};

} // namespace Aello::Breakout
