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

#include <Aello/ECS/Entity.hpp>
#include <Aello/ECS/Transform.hpp>
#include <Aello/Renderer/IPipeline.hpp>
#include <Aello/Renderer/UVRect.hpp>

#include <Aello_Physics/Components/Colliders.hpp>
#include <Aello_Physics/Components/RigidBody.hpp>
#include <Aello_Physics/PhysicsWorld.hpp>

#include <glm/glm.hpp>

namespace Aello::Breakout {

/// @brief The player-controlled paddle: owns its sprite, physics entity, and
///        left/right input state
class Paddle : public Aello::RSprite {
private:
    Aello::Entity mEntity;
    float mSpeed;
    float mWorldWidth;
    float mY;
    bool mMovingLeft = false;
    bool mMovingRight = false;

public:
    struct ConstructionParams {
        std::shared_ptr<IPipeline> pipeline;            ///< Pipeline to render the paddle through
        std::shared_ptr<ITextureAtlasAsset> atlasAsset; ///< Texture atlas asset to get the paddle's sprite from
        UVRect uvRect;                                  ///< UV rectangle in the atlas for the paddle's sprite
        glm::vec2 center;                               ///< Initial center position of the paddle in world space
        glm::vec2 size;                                 ///< Size of the paddle in world space
        glm::vec3 color;                                ///< Color of the paddle
        float speed;                                    ///< Speed at which the paddle moves
        float worldWidth;                               ///< Width of the playfield
    };

    /// @brief Construct a paddle with the given parameters
    /// @param params Construction parameters for the paddle
    Paddle(const ConstructionParams& params);

    /// @brief Register this paddle's collider/rigidbody entity in `world`
    void attachPhysics(Aello::Physics::PhysicsWorld& world, const glm::vec3& colliderHalfExtents);

    Aello::Entity entity() const;

    void setMovingLeft(bool held);
    void setMovingRight(bool held);

    /// @brief Advance x from current input, clamp to the playfield, and write
    ///        the result into both physics and this paddle's sprite
    void update(float deltaTime, IPipeline& pipeline, Aello::Physics::PhysicsWorld& world);

    /// @brief Recenter for a fresh round, in both physics and this paddle's
    ///        sprite
    void reset(IPipeline& pipeline, Aello::Physics::PhysicsWorld& world, float centerX);

    float centerX() const;
    float halfWidth() const;
    /// @brief World-space top edge y - where a ball rests/spawns above it
    float topY() const;
};

} // namespace Aello::Breakout
