/**
 * @file Brick.hpp
 * @author Shodan
 * @brief Self-contained destructible brick for BreakoutLayer
 * @version 0.1
 * @date 2026-08-16
 *
 * @copyright Copyright (c) 2026
 *
 */

#pragma once

#include <Aello/Renderer/Renderables/SpriteRenderable.hpp>

#include <Aello/ECS/Entity.hpp>
#include <Aello/ECS/IComponent.hpp>
#include <Aello/ECS/Transform.hpp>
#include <Aello/Renderer/IPipeline.hpp>
#include <Aello/Renderer/UVRect.hpp>

#include <Aello_Physics/Components/Colliders.hpp>
#include <Aello_Physics/Components/RigidBody.hpp>
#include <Aello_Physics/PhysicsWorld.hpp>

#include <glm/glm.hpp>

#include <cstdint>
#include <functional>
#include <vector>

namespace Aello::Breakout {

/// @brief Points a physics Entity back at the Brick that owns it
struct BrickRef : Aello::IComponent {
    class Brick* brick = nullptr;
};

/// @brief A destructible brick: owns its sprite, physics entity, and hit state
class Brick : public Aello::RSprite {
private:
    std::vector<UVRect> mStateUVs;
    uint8_t mMaxHits;
    uint8_t mCurrentHits;
    glm::vec3 mBaseColor;

    Aello::Entity mEntity;
    std::function<void(Brick&)> mOnBreakCallback;

public:
    struct ConstructionParams {
        std::shared_ptr<IPipeline> pipeline;            ///< Pipeline to render the brick through
        std::shared_ptr<ITextureAtlasAsset> atlasAsset; ///< Texture atlas asset to get the brick's sprite from
        std::vector<UVRect> stateUVs;                   ///< UV rectangles in the atlas for the brick's damage states
        glm::vec2 center;                               ///< Initial center position of the brick in world space
        glm::vec2 size;                                 ///< Size of the brick in world space
        glm::vec3 baseColor;                            ///< Base color of the brick
        uint8_t maxHits;                                ///< Maximum hits before the brick breaks
    };

    /// @brief Construct a brick with the given parameters
    /// @param params Construction parameters for the brick
    Brick(const ConstructionParams& params);

    /// @brief Register this brick's collider/rigidbody entity in `world`
    void attachPhysics(Aello::Physics::PhysicsWorld& world, const glm::vec3& colliderHalfExtents);

    Aello::Entity entity() const;
    uint8_t maxHits() const;
    uint8_t currentHits() const;
    bool isAlive() const;
    const glm::vec3& baseColor() const;

    /// @brief Apply one hit - breaks (removing this brick's collider) once
    ///        hits remaining reaches zero
    /// @return True if this hit broke the brick
    bool onHit(IPipeline& pipeline, Aello::Physics::PhysicsWorld& world);

    /// @brief Reset to full hits, undamaged frame, and a live collider
    void reset(IPipeline& pipeline, Aello::Physics::PhysicsWorld& world, const glm::vec3& colliderHalfExtents);

    /// @brief Callback fired once, synchronously, when this brick breaks
    void setOnBreak(std::function<void(Brick&)> callback);
};

} // namespace Aello::Breakout
