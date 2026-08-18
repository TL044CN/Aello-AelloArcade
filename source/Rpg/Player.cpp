/**
 * @file Player.cpp
 * @author Shodan
 * @brief Self-contained player character for RpgLayer
 * @version 0.1
 * @date 2026-08-18
 *
 * @copyright Copyright (c) 2026
 *
 */

#include "Rpg/Player.hpp"

#include "Rpg/Components.hpp"

#include <GLFW/glfw3.h>

namespace Aello {

Player::Player(std::shared_ptr<IPipeline> pipeline, std::shared_ptr<ITextureAtlasAsset> atlasAsset,
               const glm::vec2& center, const glm::vec2& size, AtlasAnimation idleAnim, AtlasAnimation walkAnim,
               std::array<AtlasAnimation, 3> attackAnims, float moveSpeed, size_t projectileAttackIndex,
               size_t projectileFireFrame, std::function<void(const glm::vec2&, const glm::vec2&)> onFireProjectile,
               std::function<void()> onMeleeAttack)
    : RSprite(std::move(pipeline), center, size, std::move(atlasAsset), idleAnim.frames[0]), mMoveSpeed(moveSpeed),
      mIdleAnim(std::move(idleAnim)), mWalkAnim(std::move(walkAnim)), mAttackAnims(std::move(attackAnims)),
      mProjectileAttackIndex(projectileAttackIndex), mProjectileFireFrame(projectileFireFrame),
      mOnFireProjectile(std::move(onFireProjectile)), mOnMeleeAttack(std::move(onMeleeAttack)) {}

void Player::attachEntity(IRenderer& renderer, Aello::Physics::Registry& registry) {
    onInit(renderer);
    mEntity = registry.create();
    registry.emplace<Actor>(mEntity, std::string("Player"));
    registry.emplace<SpriteRef>(mEntity, this);
    // No InputAction here: it needs an IPipeline&, which Player doesn't own a
    // reference to outside of RSprite's own private one - RpgLayer attaches
    // it after this call instead, the same way it attaches Merchant onto Npc.
}

bool Player::onKeyboard(const KeyboardEvent& event, IPipeline& pipeline) {
    switch (event.getKey()) {
    case GLFW_KEY_LEFT:
        setMoveLeftHeld(event.getAction() != GLFW_RELEASE);
        return true;
    case GLFW_KEY_RIGHT:
        setMoveRightHeld(event.getAction() != GLFW_RELEASE);
        return true;
    case GLFW_KEY_UP:
        setMoveUpHeld(event.getAction() != GLFW_RELEASE);
        return true;
    case GLFW_KEY_DOWN:
        setMoveDownHeld(event.getAction() != GLFW_RELEASE);
        return true;
    case GLFW_KEY_SPACE:
        if (event.getAction() != GLFW_PRESS) return false;
        tryAttack(pipeline);
        return true;
    default:
        return false;
    }
}

void Player::setMoveLeftHeld(bool held) {
    mMoveLeftHeld = held;
}

void Player::setMoveRightHeld(bool held) {
    mMoveRightHeld = held;
}

void Player::setMoveUpHeld(bool held) {
    mMoveUpHeld = held;
}

void Player::setMoveDownHeld(bool held) {
    mMoveDownHeld = held;
}

bool Player::update(float deltaTime, IPipeline& pipeline, float cellSize,
                    const std::function<bool(const glm::vec2&)>& blocked) {
    glm::vec2 dir(0.0f);
    if (mMoveRightHeld) dir.x += 1.0f;
    if (mMoveLeftHeld) dir.x -= 1.0f;
    if (mMoveUpHeld) dir.y += 1.0f;
    if (mMoveDownHeld) dir.y -= 1.0f;
    bool isMoving = dir.x != 0.0f || dir.y != 0.0f;
    if (isMoving) dir = glm::normalize(dir);

    if (dir.x > 0.0f)
        mFacingLeft = false;
    else if (dir.x < 0.0f)
        mFacingLeft = true;
    if (getFlipX() != mFacingLeft) setFlipX(pipeline, mFacingLeft);

    if (mAnimState == AnimState::Attack) {
        mAttackElapsed += deltaTime;

        if (not mProjectileFired && mCurrentAttackIndex == mProjectileAttackIndex &&
            attackFrameIndex() >= mProjectileFireFrame) {
            mProjectileFired = true;
            glm::vec2 direction(mFacingLeft ? -1.0f : 1.0f, 0.0f);
            mOnFireProjectile(getCenter(), direction);
        }

        if (mAttackElapsed >= mAttackDuration) {
            mAnimState = isMoving ? AnimState::Walk : AnimState::Idle;
            const AtlasAnimation& anim = isMoving ? mWalkAnim : mIdleAnim;
            playAnimation(pipeline, anim.frames, anim.frameDuration, anim.loop);
        } // else stays rooted in place until the swing finishes
        return false;
    }

    AnimState desired = isMoving ? AnimState::Walk : AnimState::Idle;
    if (desired != mAnimState) {
        mAnimState = desired;
        const AtlasAnimation& anim = isMoving ? mWalkAnim : mIdleAnim;
        playAnimation(pipeline, anim.frames, anim.frameDuration, anim.loop);
    }

    if (not isMoving) return false;

    glm::vec2 delta = dir * mMoveSpeed * deltaTime;
    glm::vec2 beforePosition = getCenter();
    glm::vec2 position = beforePosition;

    glm::vec2 tryX(position.x + delta.x, position.y);
    if (not blocked(tryX)) position.x = tryX.x;
    glm::vec2 tryY(position.x, position.y + delta.y);
    if (not blocked(tryY)) position.y = tryY.y;

    setCenter(pipeline, position);

    mStepDistanceAccum += glm::distance(beforePosition, position);
    if (mStepDistanceAccum >= cellSize) {
        mStepDistanceAccum -= cellSize;
        return true;
    }
    return false;
}

void Player::tryAttack(IPipeline& pipeline) {
    if (mAnimState == AnimState::Attack) return;

    mCurrentAttackIndex = mAttackCycleIndex;
    const AtlasAnimation& attack = mAttackAnims[mCurrentAttackIndex];
    mAttackCycleIndex = (mAttackCycleIndex + 1) % mAttackAnims.size();
    mAttackDuration = static_cast<float>(attack.frames.size()) * attack.frameDuration;
    mAttackFrameDuration = attack.frameDuration;
    mAttackElapsed = 0.0f;
    mProjectileFired = false;
    mAnimState = AnimState::Attack;
    playAnimation(pipeline, attack.frames, attack.frameDuration, false);

    if (mCurrentAttackIndex != mProjectileAttackIndex) mOnMeleeAttack();
}

void Player::reset(IPipeline& pipeline, const glm::vec2& position) {
    mMoveLeftHeld = mMoveRightHeld = mMoveUpHeld = mMoveDownHeld = false;
    mFacingLeft = false;
    mStepDistanceAccum = 0.0f;
    mAnimState = AnimState::Idle;
    setCenter(pipeline, position);
    setFlipX(pipeline, mFacingLeft);
    if (not mIdleAnim.frames.empty())
        playAnimation(pipeline, mIdleAnim.frames, mIdleAnim.frameDuration, mIdleAnim.loop);
}

Aello::Physics::Entity Player::entity() const {
    return mEntity;
}

bool Player::facingLeft() const {
    return mFacingLeft;
}

size_t Player::attackFrameIndex() const {
    if (mAnimState != AnimState::Attack || mAttackFrameDuration <= 0.0f) return 0;
    return static_cast<size_t>(mAttackElapsed / mAttackFrameDuration);
}

} // namespace Aello
