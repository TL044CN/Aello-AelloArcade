/**
 * @file Paddle.hpp
 * @author Shodan
 * @brief Self-contained player paddle for BreakoutLayer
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
#include <Aello_Physics/Components/RigidBody.hpp>
#include <Aello_Physics/Components/Transform.hpp>
#include <Aello_Physics/ECS/Entity.hpp>
#include <Aello_Physics/PhysicsWorld.hpp>

#include <glm/glm.hpp>

namespace Aello::Breakout {

/// @brief The player-controlled paddle: owns its own sprite, physics entity,
///        left/right input state, and world-bounded movement
/// @details A static (inverseMass=0) collider, driven externally by
///          update()/reset() rather than simulated - BreakoutLayer only ever
///          forwards raw Left/Right key state via setMovingLeft()/
///          setMovingRight() and calls update() once per frame; it never
///          touches this paddle's position or sprite directly.
class Paddle : public Aello::RSprite {
private:
    Aello::Physics::Entity mEntity;
    float mSpeed;
    float mWorldWidth;
    float mY;
    bool mMovingLeft = false;
    bool mMovingRight = false;

public:
    /// @param pipeline The pipeline to build this paddle's sprite against
    /// @param atlasAsset The packed atlas `uvRect` is drawn from
    /// @param uvRect The atlas region this paddle is drawn with
    /// @param center World-space starting center of this paddle
    /// @param size World-space width/height of this paddle
    /// @param color This paddle's tint
    /// @param speed World units/second this paddle moves while a direction is
    ///              held
    /// @param worldWidth The playfield's width - clamps this paddle's center
    ///                    to [halfWidth, worldWidth - halfWidth]
    Paddle(std::shared_ptr<IPipeline> pipeline, std::shared_ptr<ITextureAtlasAsset> atlasAsset, const UVRect& uvRect,
           const glm::vec2& center, const glm::vec2& size, const glm::vec3& color, float speed, float worldWidth);

    /// @brief Create this paddle's physics entity (Transform/RigidBody/
    ///        AABBCollider) in `world`, at this paddle's current sprite center
    /// @param world The physics world to register this paddle's collider in -
    ///              must outlive this paddle
    /// @param colliderHalfExtents This paddle's AABBCollider half-extents
    void attachPhysics(Aello::Physics::PhysicsWorld& world, const glm::vec3& colliderHalfExtents);

    /// @brief This paddle's physics entity, valid once attachPhysics() has been
    ///        called
    Aello::Physics::Entity entity() const {
        return mEntity;
    }

    /// @brief Set whether the Left key is currently held
    void setMovingLeft(bool held) {
        mMovingLeft = held;
    }

    /// @brief Set whether the Right key is currently held
    void setMovingRight(bool held) {
        mMovingRight = held;
    }

    /// @brief Advance this paddle's x position from its current input state,
    ///        clamp it to the playfield, and write the result into both its
    ///        physics Transform (so this frame's detect() sees it) and its own
    ///        sprite center
    /// @param deltaTime Seconds elapsed since the last update
    /// @param pipeline This paddle's own pipeline (see the constructor)
    /// @param world The same physics world passed to attachPhysics()
    void update(float deltaTime, IPipeline& pipeline, Aello::Physics::PhysicsWorld& world);

    /// @brief Recenter this paddle for a fresh round, in both physics and its
    ///        own sprite
    /// @param pipeline This paddle's own pipeline (see the constructor)
    /// @param world The same physics world passed to attachPhysics()
    /// @param centerX The x position to recenter this paddle on
    void reset(IPipeline& pipeline, Aello::Physics::PhysicsWorld& world, float centerX);

    /// @brief This paddle's current world-space x center
    float centerX() const {
        return getCenter().x;
    }

    /// @brief This paddle's world-space half-width
    float halfWidth() const {
        return getSize().x * 0.5f;
    }

    /// @brief This paddle's current world-space top edge y - where a ball
    ///        should rest/spawn just above it
    float topY() const {
        return getCenter().y + getSize().y * 0.5f;
    }
};

} // namespace Aello::Breakout
