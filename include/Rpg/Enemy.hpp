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

#include <Aello/ECS/Entity.hpp>
#include <Aello/ECS/Registry.hpp>

#include <glm/glm.hpp>

#include <functional>
#include <memory>
#include <random>

namespace Aello {

/// @brief Tuning for enemy AI behavior.
struct EnemyAIConfig {
    float moveSpeed;
    float roamRadius;
    float waitMin;
    float waitMax;
    float detectRadius;
    float giveUpMultiplier; ///< Chase abandonment distance multiplier.
    float attackRadius;
    float attackCooldown;
};

/// @brief Tuning for enemy death state.
struct EnemyDeathConfig {
    float lieDuration;
    int flashCount;
    float flashInterval;
};

/// @brief Enemy sprite and AI.
class Enemy : public Aello::RSprite {
private:
    Aello::Entity mEntity;
    Aello::Registry* mRegistry = nullptr;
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
    /// @brief Build an enemy sprite. The atlas is null. Animations come from the pipeline material.
    /// @param pipeline Pipeline for rendering.
    /// @param center Initial position.
    /// @param size Sprite size.
    /// @param idleAnim Idle animation.
    /// @param walkAnim Walk animation.
    /// @param attackAnim Attack animation.
    /// @param hurtAnim Hurt animation.
    /// @param deathAnim Death animation.
    Enemy(std::shared_ptr<IPipeline> pipeline, const glm::vec2& center, const glm::vec2& size, AtlasAnimation idleAnim,
          AtlasAnimation walkAnim, AtlasAnimation attackAnim, AtlasAnimation hurtAnim, AtlasAnimation deathAnim);

    /// @brief Register the enemy's entity components.
    /// @param maxHealth Initial health value.
    void attachEntity(IRenderer& renderer, Aello::Registry& registry, std::shared_ptr<IPipeline> shadowCastPipeline,
                      const glm::vec2& casterFootprint, float casterHeight, int maxHealth);

    Aello::Entity entity() const;

    void onDestroy(IRenderer& renderer) override;
    void onShadowPass(IPipeline& shadowCastPipeline);

    /// @brief Advance the AI state machine.
    void updateAI(float deltaTime, IPipeline& pipeline, const glm::vec2& playerPos,
                  const std::function<bool(const glm::vec2&)>& blocked, std::mt19937& rng, const EnemyAIConfig& config);

    /// @brief Advance death state.
    /// @return True once fully despawned.
    bool updateDeath(float deltaTime, const EnemyDeathConfig& config);

    /// @brief Apply damage to the enemy.
    void takeDamage(int amount, IPipeline& pipeline);

    /// @brief Check if the enemy is still alive.
    bool isAlive() const;

    /// @brief Check if the enemy can be targeted.
    bool canBeTargeted() const;

    void setVisible(bool visible);
    bool isVisible() const;
};

} // namespace Aello
