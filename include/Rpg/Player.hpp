/**
 * @file Player.hpp
 * @author Shodan
 * @brief Self-contained player character for RpgLayer
 * @version 0.1
 * @date 2026-08-18
 *
 * @copyright Copyright (c) 2026
 *
 */

#pragma once

#include <Aello/Renderer/Renderables/SpriteRenderable.hpp>

#include <Aello/Event/KeyboardEvent.hpp>
#include <Aello/Renderer/IPipeline.hpp>
#include <Aello/Resource/ITextureAtlasAsset.hpp>

#include <Aello_Physics/ECS/Entity.hpp>
#include <Aello_Physics/ECS/Registry.hpp>

#include <glm/glm.hpp>

#include <array>
#include <functional>

namespace Aello {

/// @brief The player character: owns its movement, animation, attack, and
///        keyboard-handling - free-roaming (not grid-locked like Npc), so
///        collision/attack effects are resolved through world-owned
///        callbacks (blocked/onMeleeAttack/onFireProjectile) rather than
///        anything Player knows about the tile layout or other entities.
class Player : public Aello::RSprite {
public:
    enum class AnimState { Idle, Walk, Attack };

private:
    Aello::Physics::Entity mEntity;
    float mMoveSpeed;

    bool mMoveLeftHeld = false;
    bool mMoveRightHeld = false;
    bool mMoveUpHeld = false;
    bool mMoveDownHeld = false;
    bool mFacingLeft = false;
    float mStepDistanceAccum = 0.0f;

    AtlasAnimation mIdleAnim;
    AtlasAnimation mWalkAnim;
    std::array<AtlasAnimation, 3> mAttackAnims;
    size_t mAttackCycleIndex = 0;
    AnimState mAnimState = AnimState::Idle;
    float mAttackElapsed = 0.0f;
    float mAttackDuration = 0.0f;
    float mAttackFrameDuration = 0.0f;
    size_t mCurrentAttackIndex = 0;
    bool mProjectileFired = false; ///< See update()

    size_t mProjectileAttackIndex;
    size_t mProjectileFireFrame;
    std::function<void(const glm::vec2& position, const glm::vec2& direction)> mOnFireProjectile;
    std::function<void()> mOnMeleeAttack;

    size_t attackFrameIndex() const;
    void setMoveLeftHeld(bool held);
    void setMoveRightHeld(bool held);
    void setMoveUpHeld(bool held);
    void setMoveDownHeld(bool held);
    void tryAttack(IPipeline& pipeline);

public:
    /// @param moveSpeed World units/second of movement while a direction is held
    /// @param projectileAttackIndex Which attack cycle index arms a projectile
    /// @param projectileFireFrame Frame within that attack the projectile fires on
    /// @param onFireProjectile Called once per swing, at that frame, with this
    ///                         player's position/facing - builds the actual
    ///                         Projectile, since Player has no pipeline/atlas
    ///                         to build one with
    /// @param onMeleeAttack Called once per successful non-projectile swing
    Player(std::shared_ptr<IPipeline> pipeline, std::shared_ptr<ITextureAtlasAsset> atlasAsset, const glm::vec2& center,
           const glm::vec2& size, AtlasAnimation idleAnim, AtlasAnimation walkAnim,
           std::array<AtlasAnimation, 3> attackAnims, float moveSpeed, size_t projectileAttackIndex,
           size_t projectileFireFrame, std::function<void(const glm::vec2&, const glm::vec2&)> onFireProjectile,
           std::function<void()> onMeleeAttack);

    /// @brief Build this player's sprite and register its Actor/SpriteRef/
    ///        InputAction components in `registry`
    void attachEntity(IRenderer& renderer, Aello::Physics::Registry& registry);

    /// @brief Movement (held/released) and attack (press)
    bool onKeyboard(const KeyboardEvent& event, IPipeline& pipeline);

    /// @brief Resolve movement against `blocked`, and update facing/animation/
    ///        position - also fires onFireProjectile at the configured frame
    /// @return True if the player crossed a full cellSize this frame (footstep cue)
    bool update(float deltaTime, IPipeline& pipeline, float cellSize,
                const std::function<bool(const glm::vec2&)>& blocked);

    /// @brief Reposition to `position`, in Idle, with all held-movement and
    ///        attack-cycle state cleared - for a fresh round
    void reset(IPipeline& pipeline, const glm::vec2& position);

    Aello::Physics::Entity entity() const;
    bool facingLeft() const;
};

} // namespace Aello
