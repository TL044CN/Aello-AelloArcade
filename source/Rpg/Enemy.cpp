/**
 * @file Enemy.cpp
 * @author Shodan
 * @brief Self-contained roaming/combat enemy for RpgLayer
 * @version 0.1
 * @date 2026-08-18
 *
 * @copyright Copyright (c) 2026
 *
 */

#include "Rpg/Enemy.hpp"

#include <glm/gtc/constants.hpp>

namespace Aello {

namespace {
constexpr float ceArriveEpsilon = 0.02f;

float animationDuration(const AtlasAnimation& anim) {
    return static_cast<float>(anim.frames.size()) * anim.frameDuration;
}

std::pair<glm::vec2, bool> stepToward(RSprite& sprite, const glm::vec2& position, const glm::vec2& target, float speed,
                                      float deltaTime, IPipeline& pipeline,
                                      const std::function<bool(const glm::vec2&)>& blocked) {
    glm::vec2 toTarget = target - position;
    float distance = glm::length(toTarget);
    if (distance <= ceArriveEpsilon) return {position, true};

    if (toTarget.x > 0.0f)
        sprite.setFlipX(pipeline, false);
    else if (toTarget.x < 0.0f)
        sprite.setFlipX(pipeline, true);

    glm::vec2 step = distance <= speed * deltaTime ? toTarget : glm::normalize(toTarget) * speed * deltaTime;

    glm::vec2 next = position;
    glm::vec2 tryX(next.x + step.x, next.y);
    if (not blocked(tryX)) next.x = tryX.x;
    glm::vec2 tryY(next.x, next.y + step.y);
    if (not blocked(tryY)) next.y = tryY.y;

    return {next, glm::distance(next, target) <= ceArriveEpsilon};
}
} // namespace

Enemy::Enemy(std::shared_ptr<IPipeline> pipeline, const glm::vec2& center, const glm::vec2& size,
             AtlasAnimation idleAnim, AtlasAnimation walkAnim, AtlasAnimation attackAnim, AtlasAnimation hurtAnim,
             AtlasAnimation deathAnim)
    : RSprite(std::move(pipeline), center, size, nullptr, idleAnim.frames[0]), mIdleAnim(std::move(idleAnim)),
      mWalkAnim(std::move(walkAnim)), mAttackAnim(std::move(attackAnim)), mHurtAnim(std::move(hurtAnim)),
      mDeathAnim(std::move(deathAnim)) {}

EnemyAI& Enemy::ai() {
    return mRegistry->get<EnemyAI>(mEntity);
}

const EnemyAI& Enemy::ai() const {
    return mRegistry->get<EnemyAI>(mEntity);
}

Health& Enemy::health() {
    return mRegistry->get<Health>(mEntity);
}

glm::vec2 Enemy::pickRoamTarget(const glm::vec2& origin, float roamRadius, std::mt19937& rng,
                                const std::function<bool(const glm::vec2&)>& blocked) {
    std::uniform_real_distribution<float> angleDist(0.0f, glm::two_pi<float>());
    std::uniform_real_distribution<float> radiusDist(0.0f, roamRadius);
    for (int attempt = 0; attempt < 6; ++attempt) {
        float angle = angleDist(rng);
        float radius = radiusDist(rng);
        glm::vec2 candidate = origin + glm::vec2(std::cos(angle), std::sin(angle)) * radius;
        if (not blocked(candidate)) return candidate;
    }
    return origin;
}

void Enemy::attachEntity(IRenderer& renderer, Aello::Physics::Registry& registry,
                         std::shared_ptr<IPipeline> shadowCastPipeline, const glm::vec2& casterFootprint,
                         float casterHeight, int maxHealth) {
    onInit(renderer);

    mShadowCaster =
        std::make_unique<RShadowCasterBox>(std::move(shadowCastPipeline), getCenter(), casterFootprint, casterHeight);
    mShadowCaster->onInit(renderer);

    mRegistry = &registry;
    mEntity = registry.create();
    registry.emplace<EnemyAI>(mEntity, EnemyAIState::Roam, getCenter(), getCenter(), 0.0f, 0);
    registry.emplace<Health>(mEntity, maxHealth, maxHealth);
}

void Enemy::onDestroy(IRenderer& renderer) {
    if (mShadowCaster) mShadowCaster->onDestroy(renderer);
    RSprite::onDestroy(renderer);
}

void Enemy::onShadowPass(IPipeline& shadowCastPipeline) {
    mShadowCaster->onShadowPass(shadowCastPipeline);
}

void Enemy::updateAI(float deltaTime, IPipeline& pipeline, const glm::vec2& playerPos,
                     const std::function<bool(const glm::vec2&)>& blocked, std::mt19937& rng,
                     const EnemyAIConfig& config) {
    if (not isAlive()) return;

    EnemyAI& state = ai();
    float distToPlayer = glm::distance(getCenter(), playerPos);

    auto moveTo = [&](const glm::vec2& target, float speed) {
        auto [next, arrived] = stepToward(*this, getCenter(), target, speed, deltaTime, pipeline, blocked);
        setCenter(pipeline, next);
        mShadowCaster->setCenter(next);
        return arrived;
    };

    switch (state.state) {
    case EnemyAIState::Roam:
        if (distToPlayer <= config.detectRadius) {
            state.state = EnemyAIState::Chase;
            playWalk(pipeline);
            break;
        }
        if (moveTo(state.targetPoint, config.moveSpeed)) {
            state.state = EnemyAIState::WaitAtPoint;
            std::uniform_real_distribution<float> waitDist(config.waitMin, config.waitMax);
            state.stateTimer = waitDist(rng);
            playIdle(pipeline);
        }
        break;

    case EnemyAIState::WaitAtPoint:
        if (distToPlayer <= config.detectRadius) {
            state.state = EnemyAIState::Chase;
            playWalk(pipeline);
            break;
        }
        state.stateTimer -= deltaTime;
        if (state.stateTimer <= 0.0f) {
            state.targetPoint = pickRoamTarget(state.origin, config.roamRadius, rng, blocked);
            state.state = EnemyAIState::Roam;
            playWalk(pipeline);
        }
        break;

    case EnemyAIState::Chase:
        if (distToPlayer <= config.attackRadius) {
            state.state = EnemyAIState::Attack;
            state.stateTimer = 0.0f;
            playAttack(pipeline);
            break;
        }
        if (distToPlayer > config.detectRadius * config.giveUpMultiplier) {
            state.targetPoint = state.origin;
            state.state = EnemyAIState::Roam;
            playWalk(pipeline);
            break;
        }
        moveTo(playerPos, config.moveSpeed);
        break;

    case EnemyAIState::Attack:
        state.stateTimer += deltaTime;
        if (state.stateTimer >= attackDuration()) {
            state.state = EnemyAIState::Cooldown;
            state.stateTimer = config.attackCooldown;
            playIdle(pipeline);
        }
        break;

    case EnemyAIState::Cooldown: {
        state.stateTimer -= deltaTime;
        if (state.stateTimer <= 0.0f) {
            bool stillInRange = distToPlayer <= config.detectRadius;
            state.state = stillInRange ? EnemyAIState::Chase : EnemyAIState::Roam;
            if (not stillInRange) state.targetPoint = pickRoamTarget(state.origin, config.roamRadius, rng, blocked);
            playWalk(pipeline);
        }
        break;
    }

    case EnemyAIState::Hurt: {
        state.stateTimer += deltaTime;
        if (state.stateTimer >= hurtDuration()) {
            bool stillInRange = distToPlayer <= config.detectRadius;
            state.state = stillInRange ? EnemyAIState::Chase : EnemyAIState::Roam;
            if (not stillInRange) state.targetPoint = pickRoamTarget(state.origin, config.roamRadius, rng, blocked);
            playWalk(pipeline);
        }
        break;
    }

    case EnemyAIState::Dead:
        break; // see updateDeath()
    }
}

bool Enemy::updateDeath(float deltaTime, const EnemyDeathConfig& config) {
    if (isAlive()) return false;

    EnemyAI& state = ai();
    state.stateTimer += deltaTime;

    if (state.flashesRemaining == 0 && state.stateTimer < config.lieDuration) {
        return false; // still lying there
    }
    if (state.flashesRemaining == 0) {
        state.flashesRemaining = config.flashCount * 2; // each flash is an on/off pair
        state.stateTimer = 0.0f;
        return false;
    }
    if (state.stateTimer < config.flashInterval) return false;

    state.stateTimer = 0.0f;
    setVisible(not isVisible());
    --state.flashesRemaining;
    return state.flashesRemaining == 0;
}

void Enemy::takeDamage(int amount, IPipeline& pipeline) {
    if (not canBeTargeted()) return;

    EnemyAI& state = ai();
    Health& hp = health();
    hp.current -= amount;

    if (hp.current <= 0) {
        state.state = EnemyAIState::Dead;
        state.stateTimer = 0.0f;
        state.flashesRemaining = 0;
        playDeath(pipeline);
    } else {
        state.state = EnemyAIState::Hurt;
        state.stateTimer = 0.0f;
        playHurt(pipeline);
    }
}

bool Enemy::isAlive() const {
    return ai().state != EnemyAIState::Dead;
}

bool Enemy::canBeTargeted() const {
    EnemyAIState s = ai().state;
    return s != EnemyAIState::Hurt && s != EnemyAIState::Dead;
}

void Enemy::playIdle(IPipeline& pipeline) {
    playAnimation(pipeline, mIdleAnim.frames, mIdleAnim.frameDuration, mIdleAnim.loop);
}

void Enemy::playWalk(IPipeline& pipeline) {
    playAnimation(pipeline, mWalkAnim.frames, mWalkAnim.frameDuration, mWalkAnim.loop);
}

void Enemy::playAttack(IPipeline& pipeline) {
    playAnimation(pipeline, mAttackAnim.frames, mAttackAnim.frameDuration, false);
}

void Enemy::playHurt(IPipeline& pipeline) {
    playAnimation(pipeline, mHurtAnim.frames, mHurtAnim.frameDuration, false);
}

void Enemy::playDeath(IPipeline& pipeline) {
    playAnimation(pipeline, mDeathAnim.frames, mDeathAnim.frameDuration, false);
}

float Enemy::attackDuration() const {
    return animationDuration(mAttackAnim);
}

float Enemy::hurtDuration() const {
    return animationDuration(mHurtAnim);
}

void Enemy::setVisible(bool visible) {
    mVisible = visible;
}

bool Enemy::isVisible() const {
    return mVisible;
}

Aello::Physics::Entity Enemy::entity() const {
    return mEntity;
}

} // namespace Aello
