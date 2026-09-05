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

/// @brief The paddle sprite and physics entity.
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
        std::shared_ptr<IPipeline> pipeline;            ///< Pipeline to render through.
        std::shared_ptr<ITextureAtlasAsset> atlasAsset; ///< Texture atlas asset.
        UVRect uvRect;                                  ///< UV rectangle in the atlas.
        glm::vec2 center;                               ///< Initial center position.
        glm::vec2 size;                                 ///< Paddle size.
        glm::vec3 color;                                ///< Paddle color.
        float speed;                                    ///< Movement speed.
        float worldWidth;                               ///< Playfield width.
    };

    /// @brief Construct a paddle.
    /// @param params Construction parameters.
    Paddle(const ConstructionParams& params);

    /// @brief Register the paddle's physics entity.
    void attachPhysics(Aello::Physics::PhysicsWorld& world, const glm::vec3& colliderHalfExtents);

    Aello::Entity entity() const;

    void setMovingLeft(bool held);
    void setMovingRight(bool held);

    /// @brief Update paddle position based on input.
    void update(float deltaTime, IPipeline& pipeline, Aello::Physics::PhysicsWorld& world);

    /// @brief Reset the paddle to the center.
    void reset(IPipeline& pipeline, Aello::Physics::PhysicsWorld& world, float centerX);

    float centerX() const;
    float halfWidth() const;

    /// @brief Get the top edge y position.
    float topY() const;
};

} // namespace Aello::Breakout
