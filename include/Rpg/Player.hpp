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

#include <Aello/ECS/Entity.hpp>
#include <Aello/ECS/Registry.hpp>

#include <glm/glm.hpp>

#include <array>
#include <functional>

namespace Aello {

/// @brief The player character sprite and controls.
class Player : public Aello::RSprite {
public:
    enum class AnimState { Idle, Walk, Attack };

private:
    Aello::Entity mEntity;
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
    bool mProjectileFired = false;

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
    /// @param moveSpeed Movement speed in world units per second.
    /// @param projectileAttackIndex Attack cycle index that fires a projectile.
    /// @param projectileFireFrame Frame in the attack that fires the projectile.
    /// @param onFireProjectile Callback to create the projectile.
    /// @param onMeleeAttack Callback for melee attacks.
    Player(std::shared_ptr<IPipeline> pipeline, std::shared_ptr<ITextureAtlasAsset> atlasAsset, const glm::vec2& center,
           const glm::vec2& size, AtlasAnimation idleAnim, AtlasAnimation walkAnim,
           std::array<AtlasAnimation, 3> attackAnims, float moveSpeed, size_t projectileAttackIndex,
           size_t projectileFireFrame, std::function<void(const glm::vec2&, const glm::vec2&)> onFireProjectile,
           std::function<void()> onMeleeAttack);

    /// @brief Register the player's entity components.
    void attachEntity(IRenderer& renderer, Aello::Registry& registry);

    /// @brief Handle keyboard input for movement and attacks.
    bool onKeyboard(const KeyboardEvent& event, IPipeline& pipeline);

    /// @brief Update player position and animation.
    /// @return True if a footstep occurred.
    bool update(float deltaTime, IPipeline& pipeline, float cellSize,
                const std::function<bool(const glm::vec2&)>& blocked);

    /// @brief Reset the player to an initial state.
    void reset(IPipeline& pipeline, const glm::vec2& position);

    Aello::Entity entity() const;
    bool facingLeft() const;
};

} // namespace Aello
