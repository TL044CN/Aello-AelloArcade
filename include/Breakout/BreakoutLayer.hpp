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
#include "common/SpriteRenderable.hpp"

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
///        (win or lose)
/// @details Ball/paddle/brick/wall collision is driven by Aello::Physics -
///          see mWorld's own members below. The paddle, ball, and every brick
///          are each a self-contained Breakout::Paddle/Ball/Brick (own
///          sprite, own physics entity, own per-object gameplay rules) - this
///          layer only ever calls their public API (update()/onHit()/
///          bounceOffPaddle()/...), it never reaches into their position,
///          hit count, or collider state directly. What's left here is
///          genuinely layer-level: round/score/lives state, HUD, camera,
///          audio-reactive brick glow, and orchestrating the physics world's
///          collision callback to dispatch to the right object.
class BreakoutLayer : public IPausableLayer {
private:
    static constexpr float ceWorldWidth = 16.0f;
    static constexpr float ceWorldHeight = 12.0f;
    static constexpr glm::vec2 cePaddleSize{2.2f, 0.4f};
    static constexpr glm::vec2 ceBallSize{0.35f, 0.35f};
    /// @brief The ball's tint - single source of truth shared by mBall's own
    ///        RSprite color AND mBallTrail's colorTint (see onAttach()), so the
    ///        trail always matches the ball without duplicating this color.
    static constexpr glm::vec3 ceBallColor{1.0f, 0.6f, 0.2f};
    static constexpr float cePaddleY = 0.8f;
    static constexpr float cePaddleSpeed = 10.0f;
    static constexpr float ceBallSpeed = 8.5f;
    static constexpr int ceBrickCols = 10;
    static constexpr int ceBrickRows = 5;
    static constexpr glm::vec2 ceBrickSize{1.35f, 0.5f};
    static constexpr float ceBrickGap = 0.15f;
    static constexpr float ceBrickTopY = 11.0f;

    /// @brief Uniform z half-extent every AABBCollider in this game gets - every
    ///        Transform.z is always exactly 0 here (Breakout is 2D), so z-overlap
    ///        between any two colliders is always 2*5=10, unconditionally larger
    ///        than the largest possible real x/y overlap (bounded by the paddle's
    ///        own half-width, ~1.1) - this keeps collideAABBAABB's
    ///        shallowest-penetration-axis logic from ever picking z as the
    ///        contact axis, so the ball only ever bounces in the X/Y plane.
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

    /// @brief The shared atlas every RSprite in this game samples "white" from
    ///        - a flat-tinted look (this game's whole visual style) just means
    ///        sampling a region that's always (1,1,1,1), letting the existing
    ///        `color` tint alone determine the visible result. See
    ///        materials/sprite.xml's own doc comment for why this is the
    ///        same shared atlas the RPG mode also draws from, not a
    ///        Breakout-local white.png.
    std::shared_ptr<ITextureAtlasAsset> mSpriteAtlas;

    /// @brief Declarative shader/pipeline-state/texture sources for the two
    ///        pipelines below - see materials/sprite.xml and
    ///        materials/brick.xml. Loaded here (constructor) rather than
    ///        onAttach() since IMaterialAsset::instantiate() (which needs an
    ///        IRenderer, only available in onAttach()) is the only step that
    ///        actually needs deferring; the asset load itself doesn't.
    std::shared_ptr<IMaterialAsset> mSpriteMaterialAsset;
    std::shared_ptr<IMaterialAsset> mBrickMaterialAsset;

    /// @brief Particle emitter assets - see particle_emitters/ball_trail.xml
    ///        and particle_emitters/brick_break.xml. Both are color-neutral;
    ///        the actual hue is supplied at spawn time via a runtime colorTint
    ///        (the ball's own tint for the trail, that broken brick's own
    ///        baseColor() for a burst) rather than needing a separate asset
    ///        file per color - see RParticleEmitter's own constructor doc
    ///        comment.
    std::shared_ptr<IParticleEmitterAsset> mBallTrailEmitterAsset;
    std::shared_ptr<IParticleEmitterAsset> mBrickBreakEmitterAsset;

    std::shared_ptr<IPipeline> mBrickPipeline;
    std::shared_ptr<IPipeline> mSpritePipeline;

    /// @brief Hand-built (not Material-XML-driven) - IMaterialAsset/material.xsd
    ///        deliberately excludes instanceAttributeCount (see MaterialData's
    ///        own doc comment), which every particle pipeline needs, so this
    ///        mirrors AelloTest::ParticleDemoLayer's own PipelineDesc
    ///        construction instead. Shared by the ball trail AND every
    ///        brick-break burst - all of this layer's particle effects use the
    ///        same shaders/Additive blend, so one pipeline suffices.
    PipelineDesc mParticlePipelineDesc;
    std::shared_ptr<IPipeline> mParticlePipeline;

    std::shared_ptr<OrthographicCamera> mOrthoCamera;
    std::unique_ptr<Breakout::Paddle> mPaddle;
    std::unique_ptr<Breakout::Ball> mBall;
    std::vector<std::unique_ptr<Breakout::Brick>> mBricks;
    /// @brief The "brick.state.N" regions of atlases/sprite_atlas.xml's
    ///        BreakoutBrick.png sub-image, resolved once in onAttach() and
    ///        handed to every Brick's constructor - index 0 is the undamaged
    ///        sprite, index ceBrickRows-1 the most-cracked. Each Brick only
    ///        ever indexes the [0, maxHits) prefix of this that applies to it.
    std::array<UVRect, ceBrickRows> mBrickStateUVs;
    std::unique_ptr<ScreenTextLabel> mHud;

    /// @brief The ONE texture every particle effect in this layer draws with
    ///        (every particle_emitters/*.xml this layer loads references the
    ///        identical textures/particle_spark.png), bound ONCE into
    ///        mParticlePipeline's single "diffuseTexture" descriptor slot and
    ///        owned here for the whole layer's lifetime - see
    ///        RParticleEmitter::onInitSharedTexture()'s own doc comment for why
    ///        that matters: mBallTrail and every ParticleBurstPool burst are all
    ///        initialized via onInitSharedTexture() instead of onInit(), so
    ///        NONE of them ever independently create or destroy a texture bound
    ///        to this shared slot.
    std::unique_ptr<ITexture> mParticleTexture;
    /// @brief Continuous emitter, repositioned every frame to trail the ball
    ///        (see onUpdate()) via RParticleEmitter::setCenter()
    std::unique_ptr<RParticleEmitter> mBallTrail;
    /// @brief One-shot bursts spawned when a brick breaks - see each Brick's
    ///        onBreak callback in onAttach()
    ParticleBurstPool mParticleBursts;
    /// @brief The current frame's IRenderer&, valid only between onUpdate()
    ///        setting it (right before mWorld.step()) and that same step()
    ///        call returning - a broken brick's onBreak callback (registered
    ///        once in onAttach(), long before any specific frame's IRenderer&
    ///        exists) only captures `this`, so this is how it reaches an
    ///        IRenderer& to spawn its break burst with.
    IRenderer* mFrameRenderer = nullptr;

    /// @brief Explicit zero gravity - the ball is the only entity with nonzero
    ///        inverseMass, so it's the only one integrate() ever touches; left at
    ///        PhysicsWorld's own default (0,-9.81,0) it would silently fall
    ///        instead of flying straight. Belt-and-braces with the ball's own
    ///        RigidBody::useGravity=false (see Ball::attachPhysics()).
    Aello::Physics::PhysicsWorld mWorld{glm::vec3(0.0f)};

    int mLives = 3;
    int mScore = 0;
    bool mRoundOver = false;
    bool mWon = false;
    bool mPaused = false;

    /// @brief A pre-filled immovable-but-restitution-contributing RigidBody for a
    ///        static wall collider - inverseMass=0 guarantees it never moves
    ///        (positional correction/impulse both scale by inverseMass), but
    ///        PhysicsWorld::resolve()'s bounce restitution is
    ///        min(restitutionA, restitutionB), and a collider with NO RigidBody
    ///        at all defaults to restitution=0.0 (see PhysicsDemoLayer's ground
    ///        plane for the mirror-image use of this same mechanic, deliberately,
    ///        so its spheres settle instead of bouncing forever) - without this,
    ///        the ball would stick and stop on contact instead of bouncing.
    ///        Paddle/Brick each build their own equivalent body internally (see
    ///        their own attachPhysics()) - this copy is only for the walls,
    ///        which have no dedicated class of their own.
    static Aello::Physics::RigidBody staticBouncyBody();

    /// @brief Update the HUD text with current score, lives, and round-end state
    void updateHudText(IRenderer* renderer = nullptr);

    /// @brief Start a fresh round - all bricks alive, lives/score reset,
    ///        ball/paddle centered
    void resetRound();

public:
    /// @brief Construct the layer
    /// @param fontAsset Font for the HUD label - must outlive this layer
    /// @param windowWidth The main window's width, in pixels
    /// @param windowHeight The main window's height, in pixels
    /// @param resourceManager Used once here to load this layer's sound effects -
    ///                        not stored past the constructor
    /// @param audioSystem Plays this layer's sound effects - must outlive this
    ///                    layer
    /// @param audioSettings Read for sfxVolume on every sound effect - must
    ///                       outlive this layer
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
