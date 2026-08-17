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

#include <Aello/Renderer/IPipeline.hpp>
#include <Aello/Renderer/UVRect.hpp>

#include <Aello_Physics/Components/Colliders.hpp>
#include <Aello_Physics/Components/RigidBody.hpp>
#include <Aello_Physics/Components/Transform.hpp>
#include <Aello_Physics/ECS/Entity.hpp>
#include <Aello_Physics/PhysicsWorld.hpp>

#include <glm/glm.hpp>

#include <cstdint>
#include <functional>
#include <vector>

namespace Aello::Breakout {

/// @brief Points a physics Entity back at the Brick that owns it
struct BrickRef {
    class Brick* brick = nullptr;
};

/// @brief A destructible brick: owns its sprite, physics entity, and hit state
class Brick : public Aello::RSprite {
private:
    std::vector<UVRect> mStateUVs;
    uint8_t mMaxHits;
    uint8_t mCurrentHits;
    glm::vec3 mBaseColor;

    Aello::Physics::Entity mEntity;
    std::function<void(Brick&)> mOnBreakCallback;

public:
    /// @param stateUVs Damage-state atlas regions indexed by hits taken - needs
    ///                 at least `maxHits` entries
    Brick(std::shared_ptr<IPipeline> pipeline, std::shared_ptr<ITextureAtlasAsset> atlasAsset,
          std::vector<UVRect> stateUVs, const glm::vec2& center, const glm::vec2& size, const glm::vec3& baseColor,
          uint8_t maxHits);

    /// @brief Register this brick's collider/rigidbody entity in `world`
    void attachPhysics(Aello::Physics::PhysicsWorld& world, const glm::vec3& colliderHalfExtents);

    Aello::Physics::Entity entity() const {
        return mEntity;
    }
    uint8_t maxHits() const {
        return mMaxHits;
    }
    uint8_t currentHits() const {
        return mCurrentHits;
    }
    bool isAlive() const {
        return mCurrentHits > 0;
    }
    const glm::vec3& baseColor() const {
        return mBaseColor;
    }

    /// @brief Apply one hit - breaks (removing this brick's collider) once
    ///        hits remaining reaches zero
    /// @return True if this hit broke the brick
    bool onHit(IPipeline& pipeline, Aello::Physics::PhysicsWorld& world);

    /// @brief Reset to full hits, undamaged frame, and a live collider
    void reset(IPipeline& pipeline, Aello::Physics::PhysicsWorld& world, const glm::vec3& colliderHalfExtents);

    /// @brief Callback fired once, synchronously, when this brick breaks
    void setOnBreak(std::function<void(Brick&)> callback) {
        mOnBreakCallback = std::move(callback);
    }
};

} // namespace Aello::Breakout
