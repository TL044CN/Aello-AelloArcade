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

#include "common/SpriteRenderable.hpp"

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
/// @details Emplaced onto a Brick's own physics entity by attachPhysics() -
///          BreakoutLayer's collision callback looks this up (via
///          Registry::tryGet<BrickRef>()) to dispatch a resolved contact
///          straight to Brick::onHit(), instead of mapping the entity back
///          through a parallel index/vector the way BreakoutLayer used to.
struct BrickRef {
    class Brick* brick = nullptr;
};

/// @brief A destructible brick: owns its own sprite (via RSprite), its own
///        physics entity/collider, and its own hits-remaining state
/// @details BreakoutLayer builds one of these per grid cell and otherwise only
///          ever calls its public API (attachPhysics()/onHit()/reset()) - it
///          never reaches into hit counts or collider state directly. Damage
///          state is shown by switching among `stateUVs`, a shared table of
///          atlas regions (see BreakoutLayer's own mBrickStateUVs) indexed by
///          hits already taken (0 = undamaged); `stateUVs` must have at least
///          `maxHits` entries.
class Brick : public Aello::RSprite {
private:
    std::vector<UVRect> mStateUVs;
    uint8_t mMaxHits;
    uint8_t mCurrentHits;
    glm::vec3 mBaseColor;

    Aello::Physics::Entity mEntity;

    /// @brief Invoked once, synchronously, from onHit() the moment mCurrentHits
    ///        reaches zero - see setOnBreak()
    std::function<void(Brick&)> mOnBreakCallback;

public:
    /// @brief Construct a new, undamaged Brick
    /// @param pipeline The pipeline to build this brick's sprite against - see
    ///                 RSprite's own doc comment on why this is an
    ///                 already-resolved pipeline, not a PipelineDesc
    /// @param atlasAsset The packed atlas `stateUVs` regions are drawn from
    /// @param stateUVs Damage-state atlas regions, indexed by hits taken - must
    ///                 have at least `maxHits` entries; index 0 is shown now
    /// @param center World-space center of this brick
    /// @param size World-space width/height of this brick
    /// @param baseColor This brick's tint, shared with its break-particle burst
    /// @param maxHits How many hits this brick can take before breaking
    Brick(std::shared_ptr<IPipeline> pipeline, std::shared_ptr<ITextureAtlasAsset> atlasAsset,
          std::vector<UVRect> stateUVs, const glm::vec2& center, const glm::vec2& size, const glm::vec3& baseColor,
          uint8_t maxHits);

    /// @brief Create this brick's physics entity (Transform/RigidBody/
    ///        AABBCollider/BrickRef) in `world`, at this brick's current sprite
    ///        center
    /// @details Called once, after construction - separate from the
    ///          constructor for the same reason RSprite::onInit() is separate
    ///          from its own constructor: this brick's world-space center must
    ///          already be final before an entity is created at it.
    /// @param world The physics world to register this brick's collider in -
    ///              must outlive this brick
    /// @param colliderHalfExtents This brick's AABBCollider half-extents
    void attachPhysics(Aello::Physics::PhysicsWorld& world, const glm::vec3& colliderHalfExtents);

    /// @brief This brick's physics entity, valid once attachPhysics() has been
    ///        called
    Aello::Physics::Entity entity() const {
        return mEntity;
    }

    /// @brief How many hits this brick can take before breaking
    uint8_t maxHits() const {
        return mMaxHits;
    }

    /// @brief How many hits this brick has left before breaking
    uint8_t currentHits() const {
        return mCurrentHits;
    }

    /// @brief Whether this brick has any hits remaining - false once broken
    bool isAlive() const {
        return mCurrentHits > 0;
    }

    const glm::vec3& baseColor() const {
        return mBaseColor;
    }

    /// @brief Apply one hit: decrement hits remaining and switch to the
    ///        matching damage-state frame, or - once hits remaining reaches
    ///        zero - remove this brick's own AABBCollider from `world` and
    ///        invoke the onBreak callback (if set)
    /// @param pipeline This brick's own pipeline (see the constructor)
    /// @param world The same physics world passed to attachPhysics()
    /// @return True if this hit broke the brick, false otherwise
    bool onHit(IPipeline& pipeline, Aello::Physics::PhysicsWorld& world);

    /// @brief Reset this brick back to full hits, undamaged frame, and a live
    ///        AABBCollider - for a fresh round
    /// @param pipeline This brick's own pipeline (see the constructor)
    /// @param world The same physics world passed to attachPhysics()
    /// @param colliderHalfExtents This brick's AABBCollider half-extents
    void reset(IPipeline& pipeline, Aello::Physics::PhysicsWorld& world, const glm::vec3& colliderHalfExtents);

    /// @brief Set the callback invoked once, synchronously, when this brick
    ///        breaks (see onHit())
    /// @param callback Given this brick itself, so it can read baseColor()/
    ///                 getCenter() for a break-particle burst, score, etc.
    void setOnBreak(std::function<void(Brick&)> callback) {
        mOnBreakCallback = std::move(callback);
    }
};

} // namespace Aello::Breakout
