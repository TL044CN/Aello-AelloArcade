/**
 * @file RpgLayer.hpp
 * @author Shodan
 * @brief A small, self-contained top-down "RPG-like" walk-around demo
 * @version 0.1
 * @date 2026-08-12
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include "Components.hpp"
#include "Rpg/Enemy.hpp"
#include "Rpg/Npc.hpp"
#include "Rpg/Player.hpp"
#include "Rpg/Projectile.hpp"
#include "common/AudioSettings.hpp"
#include "common/IPausableLayer.hpp"
#include "common/ShadowCasterBox.hpp"
#include <Aello/Renderer/Renderables/SpriteRenderable.hpp>

#include <Aello/Core/AudioSystem.hpp>
#include <Aello/Event/KeyboardEvent.hpp>
#include <Aello/Platform/Vulkan/VulkanOrthographicCamera.hpp>
#include <Aello/Renderer/IRenderTarget.hpp>
#include <Aello/Renderer/LightRegistry.hpp>
#include <Aello/Renderer/Renderables/ScreenTextLabel.hpp>
#include <Aello/Resource/IAudioAsset.hpp>
#include <Aello/Resource/IFontAsset.hpp>
#include <Aello/Resource/IMaterialAsset.hpp>
#include <Aello/Resource/ITextureAtlasAsset.hpp>
#include <Aello/Resource/ResourceManager.hpp>

#include <Aello_GUI/Core/IWidget.hpp>

#include <Aello_Physics/ECS/Registry.hpp>

#include <glm/glm.hpp>

#include <array>
#include <memory>
#include <random>
#include <string>
#include <string_view>
#include <vector>

namespace Aello {

/// @brief A small top-down tile map: player, a Guard/Merchant, and several
///        roaming Orc enemies. Player/Enemy/Npc/Projectile each own their own
///        rendering, movement, animation, and (Enemy/Player) input/AI/combat
///        decisions - this layer orchestrates the collection of them (world
///        layout, collision, camera, lighting, spawning, HUD).
class RpgLayer : public IPausableLayer {
private:
    static constexpr int ceGridCols = 16;
    static constexpr int ceGridRows = 12;
    static constexpr float ceCellSize = 1.0f;
    static constexpr glm::ivec2 cePlayerStartCell{3, 3};

    static constexpr int ceViewportCols = 10;
    static constexpr int ceViewportRows = 8;

    static constexpr float ceLightHeight = 3.0f * ceCellSize;

    static constexpr glm::vec2 ceActorCasterFootprint{0.5f * ceCellSize, 0.5f * ceCellSize};
    static constexpr float ceActorCasterHeight = 0.8f * ceCellSize;
    static constexpr glm::vec2 ceCrateCasterFootprint{0.75f * ceCellSize, 0.75f * ceCellSize};
    static constexpr float ceCrateCasterHeight = 0.6f * ceCellSize;

    static constexpr float ceCePlayerSpeed = 3.0f * ceCellSize;
    static constexpr glm::vec2 ceCollisionSize{0.6f * ceCellSize, 0.6f * ceCellSize};
    static constexpr float ceInteractRadius = 1.1f * ceCellSize;
    static constexpr float ceMeleeRange = 1.1f * ceCellSize;

    static constexpr glm::vec3 ceNpcRedTint{1.0f, 0.35f, 0.35f};

    static constexpr size_t ceProjectileAttackIndex = 2;
    static constexpr size_t ceProjectileFireFrame = 8;
    static constexpr float ceProjectileSpeed = 8.0f * ceCellSize;
    static constexpr float ceProjectileMaxRange = 12.0f * ceCellSize;
    static constexpr glm::vec2 ceProjectileSize{0.4f * ceCellSize, 0.4f * ceCellSize};
    static constexpr float ceProjectileHitRadius = 0.6f * ceCellSize;

    static constexpr int ceMeleeDamage = 1;
    static constexpr int ceProjectileDamage = 1;

    static constexpr int ceInitialEnemyCount = 3;
    static constexpr int ceEnemyMaxHealth = 3;
    static constexpr EnemyAIConfig ceEnemyAIConfig{
        /*moveSpeed=*/2.0f * ceCellSize,
        /*roamRadius=*/3.0f * ceCellSize,
        /*waitMin=*/3.0f,
        /*waitMax=*/5.0f,
        /*detectRadius=*/4.0f * ceCellSize,
        /*giveUpMultiplier=*/1.5f,
        /*attackRadius=*/1.0f * ceCellSize,
        /*attackCooldown=*/1.0f,
    };
    static constexpr EnemyDeathConfig ceEnemyDeathConfig{
        /*lieDuration=*/2.0f,
        /*flashCount=*/4,
        /*flashInterval=*/0.15f,
    };
    static constexpr float ceEnemyRespawnDelay = 4.0f;
    static constexpr float ceEnemySpawnMinPlayerDistance = 3.0f * ceCellSize;

    std::mt19937 mRng{std::random_device{}()};

    std::vector<std::unique_ptr<Projectile>> mProjectiles;
    /// @brief Seconds remaining per enemy awaiting respawn
    std::vector<float> mRespawnTimers;

    std::shared_ptr<IFontAsset> mFontAsset;
    uint32_t mWindowWidth;
    uint32_t mWindowHeight;

    AudioSystem& mAudioSystem;
    AudioSettings& mAudioSettings;
    std::shared_ptr<IAudioAsset> mStepSfx;

    std::shared_ptr<IMaterialAsset> mSpriteMaterialAsset;
    std::shared_ptr<IMaterialAsset> mFloorMaterialAsset;
    std::shared_ptr<ITextureAtlasAsset> mSpriteAtlas;
    std::shared_ptr<ITextureAtlasAsset> mFloorAtlas;
    std::shared_ptr<ITextureAtlasAsset> mFloorNormalAtlas;

    std::vector<Item> mMerchantItems;
    GUI::IWidget* mShopWindowRoot;

    std::shared_ptr<VulkanOrthographicCamera> mOrthoCamera;

    MaterialInstance mSpriteMaterial;
    MaterialInstance mFloorMaterial;
    std::shared_ptr<IPipeline> mSpritePipeline;
    std::shared_ptr<IPipeline> mFloorPipeline;
    std::unique_ptr<ITexture> mFloorNormalMap;

    std::unique_ptr<LightRegistry> mLightRegistry;
    std::vector<std::shared_ptr<IPipeline>> mShadowCubeCastPipelines;

    std::vector<std::unique_ptr<RSprite>> mFloorSprites;
    std::vector<std::unique_ptr<RSprite>> mBorderWalls;

    struct ObstacleCell {
        glm::ivec2 cell;
        std::string_view chasmRegion;
    };
    std::vector<ObstacleCell> mObstacleCells;
    std::vector<std::unique_ptr<RSprite>> mObstacleSprites;
    std::vector<std::unique_ptr<RShadowCasterBox>> mObstacleShadowCasters;

    Aello::Physics::Registry mRegistry;

    std::unique_ptr<Player> mPlayer;
    std::unique_ptr<RShadowCasterBox> mPlayerShadowCaster;

    /// @brief Guard and Merchant only - static, grid-locked, no combat
    std::vector<std::unique_ptr<Npc>> mNpcs;
    /// @brief Index-aligned with mNpcs (Guard=0, Merchant=1)
    std::vector<std::unique_ptr<RShadowCasterBox>> mNpcShadowCasters;

    /// @brief Identity-compared in onShadowPass() to skip a light's own
    ///        nearby actor's self-shadow
    std::shared_ptr<PointLight> mPlayerTorch;
    std::shared_ptr<PointLight> mMerchantTorch;
    std::shared_ptr<PointLight> mGuardTorch;

    std::vector<std::unique_ptr<Enemy>> mEnemies;

    /// @brief The NPC entity the player is currently adjacent to, or null
    Aello::Physics::Entity mAdjacentEntity;
    std::string mInteractionMessage;

    std::unique_ptr<ScreenTextLabel> mHud;

    IRenderer* mRenderer = nullptr;

    bool mPaused = false;

    glm::vec2 cellCenter(const glm::ivec2& cell) const;
    glm::ivec2 worldToCell(const glm::vec2& position) const;
    bool isBorder(const glm::ivec2& cell) const;
    bool isObstacle(const glm::ivec2& cell) const;
    std::string wallRegionFor(const glm::ivec2& cell) const;
    bool collidesAt(const glm::vec2& pos) const;
    Aello::Physics::Entity adjacentEntity() const;

    /// @brief Nearest Enemy::canBeTargeted() enemy within `radius` of `from`
    Enemy* nearestLivingEnemy(const glm::vec2& from, float radius);

    /// @brief Random unobstructed cell center, away from the player
    glm::vec2 pickSpawnPoint();
    void spawnEnemy(IRenderer& renderer, const glm::vec2& spawnPoint);

    std::unique_ptr<RShadowCasterBox> makeActorShadowCaster(IRenderer& renderer, const glm::vec2& center);
    void updateCamera(const glm::vec2& focus);

public:
    RpgLayer(std::shared_ptr<IFontAsset> fontAsset, uint32_t windowWidth, uint32_t windowHeight,
             ResourceManager& resourceManager, AudioSystem& audioSystem, AudioSettings& audioSettings,
             std::vector<Item> merchantItems, GUI::IWidget* shopWindowRoot);

    void setPaused(bool paused) override;
    bool isPaused() const override;
    void reset() override;
    void onAttach(IRenderer& renderer) override;
    void onDetach() override;
    void onDestroy(IRenderer& renderer) override;
    void onShadowPass(IRenderer& renderer) override;
    void onRender(IRenderer& renderer) override;
    void onUpdate(float deltaTime, IRenderer& renderer) override;

    /// @brief Forwards to every entity's InputAction component
    bool onKeyboard(const KeyboardEvent& event) override;
};

} // namespace Aello
