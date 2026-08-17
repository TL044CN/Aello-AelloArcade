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

#include <Aello/Renderer/Renderables/SpriteRenderable.hpp>

#include <Aello/Renderer/IPipeline.hpp>
#include <Aello/Renderer/UVRect.hpp>

#include <Aello_Physics/Components/Colliders.hpp>
#include <Aello_Physics/Components/RigidBody.hpp>
#include <Aello_Physics/Components/Transform.hpp>
#include <Aello_Physics/ECS/Entity.hpp>
#include <Aello_Physics/PhysicsWorld.hpp>

#include <glm/glm.hpp>

namespace Aello::Breakout {

/// @brief The player-controlled paddle: owns its sprite, physics entity, and
///        left/right input state
class Paddle : public Aello::RSprite {
private:
    Aello::Physics::Entity mEntity;
    float mSpeed;
    float mWorldWidth;
    float mY;
    bool mMovingLeft = false;
    bool mMovingRight = false;

public:
    /// @param worldWidth The playfield's width - clamps this paddle's center
    ///                    to [halfWidth, worldWidth - halfWidth]
    Paddle(std::shared_ptr<IPipeline> pipeline, std::shared_ptr<ITextureAtlasAsset> atlasAsset, const UVRect& uvRect,
           const glm::vec2& center, const glm::vec2& size, const glm::vec3& color, float speed, float worldWidth);

    /// @brief Register this paddle's collider/rigidbody entity in `world`
    void attachPhysics(Aello::Physics::PhysicsWorld& world, const glm::vec3& colliderHalfExtents);

    Aello::Physics::Entity entity() const {
        return mEntity;
    }

    void setMovingLeft(bool held) {
        mMovingLeft = held;
    }
    void setMovingRight(bool held) {
        mMovingRight = held;
    }

    /// @brief Advance x from current input, clamp to the playfield, and write
    ///        the result into both physics and this paddle's sprite
    void update(float deltaTime, IPipeline& pipeline, Aello::Physics::PhysicsWorld& world);

    /// @brief Recenter for a fresh round, in both physics and this paddle's
    ///        sprite
    void reset(IPipeline& pipeline, Aello::Physics::PhysicsWorld& world, float centerX);

    float centerX() const {
        return getCenter().x;
    }
    float halfWidth() const {
        return getSize().x * 0.5f;
    }
    /// @brief World-space top edge y - where a ball rests/spawns above it
    float topY() const {
        return getCenter().y + getSize().y * 0.5f;
    }
};

} // namespace Aello::Breakout
