/**
 * @file BreakoutLayer.hpp
 * @author Shodan
 * @brief A small, self-contained Breakout game mode
 * @version 0.1
 * @date 2026-08-12
 *
 * @copyright Copyright (c) 2026
 *
 */

#pragma once

#include "Breakout/Ball.hpp"
#include "Breakout/Brick.hpp"
#include "Breakout/Paddle.hpp"

#include "common/AudioSettings.hpp"
#include "common/IPausableLayer.hpp"
#include "common/ParticleBurstPool.hpp"
#include <Aello/Renderer/Renderables/SpriteRenderable.hpp>

#include <Aello/Camera/OrthographicCamera.hpp>
#include <Aello/Core/AudioSystem.hpp>
#include <Aello/Event/KeyboardEvent.hpp>
#include <Aello/Renderer/IRenderer.hpp>
#include <Aello/Renderer/PipelineDesc.hpp>
#include <Aello/Renderer/Renderables/ParticleEmitterRenderable.hpp>
#include <Aello/Renderer/Renderables/ScreenTextLabel.hpp>
#include <Aello/Resource/IAudioAsset.hpp>
#include <Aello/Resource/IFontAsset.hpp>
#include <Aello/Resource/IMaterialAsset.hpp>
#include <Aello/Resource/IParticleEmitterAsset.hpp>
#include <Aello/Resource/ITextureAtlasAsset.hpp>
#include <Aello/Resource/ResourceManager.hpp>

#include <Aello_Physics/PhysicsWorld.hpp>

#include <glm/glm.hpp>

#include <array>
#include <memory>
#include <vector>

namespace Aello {

/// @brief Breakout: a paddle (held Left/Right), one ball, a grid of
///        destructible bricks - 3 lives, restart on Enter once the round ends
/// @details Paddle/Ball/Brick each own their sprite, physics entity, and
///          per-object rules; this layer only calls their public API and
///          otherwise just owns round/score/lives, HUD, camera, and the
///          physics collision callback that dispatches to the right object.
class BreakoutLayer : public IPausableLayer {
private:
    static constexpr float ceWorldWidth = 16.0f;
    static constexpr float ceWorldHeight = 12.0f;
    static constexpr glm::vec2 cePaddleSize{2.2f, 0.4f};
    static constexpr glm::vec2 ceBallSize{0.35f, 0.35f};
    static constexpr glm::vec3 ceBallColor{1.0f, 0.6f, 0.2f};
    static constexpr float cePaddleY = 0.8f;
    static constexpr float cePaddleSpeed = 10.0f;
    static constexpr float ceBallSpeed = 8.5f;
    static constexpr int ceBrickCols = 10;
    static constexpr int ceBrickRows = 5;
    static constexpr glm::vec2 ceBrickSize{1.35f, 0.5f};
    static constexpr float ceBrickGap = 0.15f;
    static constexpr float ceBrickTopY = 11.0f;

    /// @brief Collider z half-extent - kept larger than any real x/y overlap
    ///        so z is never picked as the bounce axis in this 2D game
    static constexpr float ceColliderZHalfExtent = 5.0f;

    std::shared_ptr<IFontAsset> mFontAsset;
    uint32_t mWindowWidth;
    uint32_t mWindowHeight;

    AudioSystem& mAudioSystem;
    AudioSettings& mAudioSettings;
    std::shared_ptr<IAudioAsset> mBounceSfx;
    std::shared_ptr<IAudioAsset> mBreakSfx;
    std::shared_ptr<IAudioAsset> mLoseSfx;
    std::shared_ptr<IAudioAsset> mWinSfx;

    std::shared_ptr<ITextureAtlasAsset> mSpriteAtlas;

    std::shared_ptr<IMaterialAsset> mSpriteMaterialAsset;
    std::shared_ptr<IMaterialAsset> mBrickMaterialAsset;

    std::shared_ptr<IParticleEmitterAsset> mBallTrailEmitterAsset;
    std::shared_ptr<IParticleEmitterAsset> mBrickBreakEmitterAsset;

    std::shared_ptr<IPipeline> mBrickPipeline;
    std::shared_ptr<IPipeline> mSpritePipeline;

    /// @brief Hand-built since IMaterialAsset can't express instanceAttributeCount
    PipelineDesc mParticlePipelineDesc;
    std::shared_ptr<IPipeline> mParticlePipeline;

    std::shared_ptr<OrthographicCamera> mOrthoCamera;
    std::unique_ptr<Breakout::Paddle> mPaddle;
    std::unique_ptr<Breakout::Ball> mBall;
    std::vector<std::unique_ptr<Breakout::Brick>> mBricks;
    /// @brief Damage-state atlas regions handed to every Brick, indexed by hits
    ///        taken (0 = undamaged)
    std::array<UVRect, ceBrickRows> mBrickStateUVs;
    std::unique_ptr<ScreenTextLabel> mHud;

    /// @brief Shared texture bound once into mParticlePipeline - see
    ///        RParticleEmitter::onInitSharedTexture()
    std::unique_ptr<ITexture> mParticleTexture;
    std::unique_ptr<RParticleEmitter> mBallTrail;
    ParticleBurstPool mParticleBursts;
    /// @brief Valid only during mWorld.step() - lets a broken brick's onBreak
    ///        callback reach an IRenderer& to spawn its burst
    IRenderer* mFrameRenderer = nullptr;

    Aello::Physics::PhysicsWorld mWorld{glm::vec3(0.0f)};

    int mLives = 3;
    int mScore = 0;
    bool mRoundOver = false;
    bool mWon = false;
    bool mPaused = false;

    /// @brief Static, bouncy RigidBody for wall colliders - Paddle/Brick build
    ///        their own equivalent internally
    static Aello::Physics::RigidBody staticBouncyBody();

    void updateHudText(IRenderer* renderer = nullptr);
    void resetRound();

public:
    BreakoutLayer(std::shared_ptr<IFontAsset> fontAsset, uint32_t windowWidth, uint32_t windowHeight,
                  ResourceManager& resourceManager, AudioSystem& audioSystem, AudioSettings& audioSettings);

    void setPaused(bool paused) override;
    bool isPaused() const override {
        return mPaused;
    }
    void reset() override {
        resetRound();
    }

    void onAttach(IRenderer& renderer) override;
    void onDetach() override {}
    void onDestroy(IRenderer& renderer) override;
    void onRender(IRenderer& renderer) override;
    void onUpdate(float deltaTime, IRenderer& renderer) override;
    bool onKeyboard(const KeyboardEvent& event) override;
};

} // namespace Aello
