/**
 * @file Enemy.hpp
 * @author Shodan
 * @brief Self-contained roaming/combat enemy for RpgLayer
 * @version 0.1
 * @date 2026-08-18
 *
 * @copyright Copyright (c) 2026
 *
 */

#pragma once

#include "Rpg/Components.hpp"
#include "common/ShadowCasterBox.hpp"
#include <Aello/Renderer/Renderables/SpriteRenderable.hpp>

#include <Aello/Renderer/IPipeline.hpp>
#include <Aello/Resource/ITextureAtlasAsset.hpp>

#include <Aello_Physics/ECS/Entity.hpp>
#include <Aello_Physics/ECS/Registry.hpp>

#include <glm/glm.hpp>

#include <functional>
#include <memory>
#include <random>

namespace Aello {

/// @brief Tuning for Enemy::updateAI()
struct EnemyAIConfig {
    float moveSpeed;
    float roamRadius;
    float waitMin;
    float waitMax;
    float detectRadius;
    float giveUpMultiplier; ///< Chase gives up once the player is this many times past detectRadius
    float attackRadius;
    float attackCooldown;
};

/// @brief Tuning for Enemy::updateDeath()
struct EnemyDeathConfig {
    float lieDuration;
    int flashCount;
    float flashInterval;
};

/// @brief A roaming/combat enemy - owns its sprite/shadow-caster/movement and
///        its own EnemyAI/Health components
class Enemy : public Aello::RSprite {
private:
    Aello::Physics::Entity mEntity;
    Aello::Physics::Registry* mRegistry = nullptr;
    std::unique_ptr<RShadowCasterBox> mShadowCaster;
    bool mVisible = true;

    AtlasAnimation mIdleAnim;
    AtlasAnimation mWalkAnim;
    AtlasAnimation mAttackAnim;
    AtlasAnimation mHurtAnim;
    AtlasAnimation mDeathAnim;

    EnemyAI& ai();
    const EnemyAI& ai() const;
    Health& health();

    static glm::vec2 pickRoamTarget(const glm::vec2& origin, float roamRadius, std::mt19937& rng,
                                    const std::function<bool(const glm::vec2&)>& blocked);

    void playIdle(IPipeline& pipeline);
    void playWalk(IPipeline& pipeline);
    void playAttack(IPipeline& pipeline);
    void playHurt(IPipeline& pipeline);
    void playDeath(IPipeline& pipeline);

    float attackDuration() const;
    float hurtDuration() const;

public:
    /// @details Always constructs with a null atlas - see Projectile's own
    ///          doc comment for why
    Enemy(std::shared_ptr<IPipeline> pipeline, const glm::vec2& center, const glm::vec2& size, AtlasAnimation idleAnim,
          AtlasAnimation walkAnim, AtlasAnimation attackAnim, AtlasAnimation hurtAnim, AtlasAnimation deathAnim);

    /// @param maxHealth Both Health::current and ::max
    void attachEntity(IRenderer& renderer, Aello::Physics::Registry& registry,
                      std::shared_ptr<IPipeline> shadowCastPipeline, const glm::vec2& casterFootprint,
                      float casterHeight, int maxHealth);

    void onDestroy(IRenderer& renderer) override;
    void onShadowPass(IPipeline& shadowCastPipeline);

    /// @brief Advance the Roam/WaitAtPoint/Chase/Attack/Cooldown/Hurt state
    ///        machine - no-op unless isAlive()
    void updateAI(float deltaTime, IPipeline& pipeline, const glm::vec2& playerPos,
                  const std::function<bool(const glm::vec2&)>& blocked, std::mt19937& rng, const EnemyAIConfig& config);

    /// @brief Advance the Dead-state lying/flashing sub-timeline
    /// @return True once fully despawned - caller should onDestroy()/erase it
    bool updateDeath(float deltaTime, const EnemyDeathConfig& config);

    /// @brief Enters Hurt, or Dead if this brings Health to 0 - no-op unless canBeTargeted()
    void takeDamage(int amount, IPipeline& pipeline);

    bool isAlive() const;       ///< False once Dead
    bool canBeTargeted() const; ///< False while Hurt or Dead

    void setVisible(bool visible);
    bool isVisible() const;

    Aello::Physics::Entity entity() const;
};

} // namespace Aello
