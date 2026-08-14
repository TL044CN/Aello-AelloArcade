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

#include "common/AudioSettings.hpp"
#include "common/IPausableLayer.hpp"
#include "common/ParticleBurstPool.hpp"
#include "common/SpriteRenderable.hpp"

#include <Aello/Camera/OrthographicCamera.hpp>
#include <Aello/Core/AudioSystem.hpp>
#include <Aello/Core/Logger.hpp>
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

#include <Aello_Physics/Components/Colliders.hpp>
#include <Aello_Physics/Components/RigidBody.hpp>
#include <Aello_Physics/Components/Transform.hpp>
#include <Aello_Physics/PhysicsWorld.hpp>

#include <GLFW/glfw3.h>
#include <glm/glm.hpp>

#include <array>
#include <cmath>
#include <format>
#include <memory>
#include <ranges>
#include <vector>

namespace Aello {

/// @brief Breakout: a paddle (held Left/Right), one ball, a grid of
///        destructible bricks - 3 lives, restart on Enter once the round ends
///        (win or lose)
/// @details Ball/paddle/brick/wall collision is driven by Aello::Physics -
///          see mWorld's own members below. Everything else (ball rotation,
///          brick glow/audio-reactivity, HUD, scoring, lives) stays plain
///          per-frame game logic, untouched by the physics migration.
class BreakoutLayer : public IPausableLayer {
private:
  static constexpr float kWorldWidth = 16.0f;
  static constexpr float kWorldHeight = 12.0f;
  static constexpr glm::vec2 kPaddleSize{2.2f, 0.4f};
  static constexpr glm::vec2 kBallSize{0.35f, 0.35f};
  static constexpr float kPaddleY = 0.8f;
  static constexpr float kPaddleSpeed = 10.0f;
  static constexpr float kBallSpeed = 8.5f;
  static constexpr int kBrickCols = 10;
  static constexpr int kBrickRows = 5;
  static constexpr glm::vec2 kBrickSize{1.35f, 0.5f};
  static constexpr float kBrickGap = 0.15f;
  static constexpr float kBrickTopY = 11.0f;

  /// @brief Uniform z half-extent every AABBCollider in this game gets - every
  ///        Transform.z is always exactly 0 here (Breakout is 2D), so z-overlap
  ///        between any two colliders is always 2*5=10, unconditionally larger
  ///        than the largest possible real x/y overlap (bounded by the paddle's
  ///        own half-width, ~1.1) - this keeps collideAABBAABB's
  ///        shallowest-penetration-axis logic from ever picking z as the
  ///        contact axis, so the ball only ever bounces in the X/Y plane.
  static constexpr float kColliderZHalfExtent = 5.0f;

  /// @brief Maps a collided brick Entity back to its index into
  ///        mBricks/mBrickAlive/mBrickEntities - see the collision callback in
  ///        onAttach()
  struct BrickTag {
    std::size_t index;
  };

  std::shared_ptr<IFontAsset> mFontAsset;
  uint32_t mWindowWidth;
  uint32_t mWindowHeight;

  AudioSystem &mAudioSystem;
  AudioSettings &mAudioSettings;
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
  ///        and
  ///        particle_emitters/brick_break_{red,orange,yellow,green,blue}.xml.
  ///        One break asset per brick row so a broken brick's burst glows in
  ///        that row's own color (see mBrickBaseColors below) - indexed by
  ///        row, same as the rowColor switch in onAttach().
  std::shared_ptr<IParticleEmitterAsset> mBallTrailEmitterAsset;
  std::array<std::shared_ptr<IParticleEmitterAsset>, kBrickRows>
      mBrickBreakEmitterAssets;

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
  std::unique_ptr<RSprite> mPaddle;
  std::unique_ptr<RSprite> mBall;
  std::vector<std::unique_ptr<RSprite>> mBricks;
  std::vector<bool> mBrickAlive;
  std::vector<glm::vec3> mBrickBaseColors;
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
  /// @brief One-shot bursts spawned when a brick breaks - see the collision
  ///        callback in onAttach()
  ParticleBurstPool mParticleBursts;
  /// @brief The current frame's IRenderer&, valid only between onUpdate()
  ///        setting it (right before mWorld.step()) and that same step()
  ///        call returning - the physics collision callback below only
  ///        captures `this` (it's registered once in onAttach(), long before
  ///        any specific frame's IRenderer& exists), so this is how it
  ///        reaches an IRenderer& to spawn a brick-break burst with.
  IRenderer *mFrameRenderer = nullptr;

  /// @brief Explicit zero gravity - the ball is the only entity with nonzero
  ///        inverseMass, so it's the only one integrate() ever touches; left at
  ///        PhysicsWorld's own default (0,-9.81,0) it would silently fall
  ///        instead of flying straight. Belt-and-braces with the ball's own
  ///        RigidBody::useGravity=false below.
  Aello::Physics::PhysicsWorld mWorld{glm::vec3(0.0f)};
  Aello::Physics::Entity mBallEntity;
  Aello::Physics::Entity mPaddleEntity;
  std::vector<Aello::Physics::Entity> mBrickEntities;

  float mBallRotation = 0.0f;
  float mBallRotationSpeed = 0.0f;
  float mPaddleX = kWorldWidth * 0.5f;
  bool mLeftHeld = false;
  bool mRightHeld = false;
  int mLives = 3;
  int mScore = 0;
  bool mRoundOver = false;
  bool mWon = false;
  bool mPaused = false;

  /// @brief A pre-filled immovable-but-restitution-contributing RigidBody for a
  ///        static collider (paddle/bricks/walls) - inverseMass=0 guarantees it
  ///        never moves (positional correction/impulse both scale by
  ///        inverseMass), but PhysicsWorld::resolve()'s bounce restitution is
  ///        min(restitutionA, restitutionB), and a collider with NO RigidBody
  ///        at all defaults to restitution=0.0 (see PhysicsDemoLayer's ground
  ///        plane for the mirror-image use of this same mechanic, deliberately,
  ///        so its spheres settle instead of bouncing forever) - without this,
  ///        the ball would stick and stop on contact instead of bouncing.
  static Aello::Physics::RigidBody staticBouncyBody() {
    Aello::Physics::RigidBody body;
    body.inverseMass = 0.0f;
    body.restitution = 1.0f;
    body.useGravity = false;
    return body;
  }

  /// @brief Reposition the ball above the paddle with a fixed starting velocity
  void resetBall() {
    auto &registry = mWorld.registry();
    registry.get<Aello::Physics::Transform>(mBallEntity).position = glm::vec3(
        mPaddleX, kPaddleY + kPaddleSize.y * 0.5f + kBallSize.y, 0.0f);
    registry.get<Aello::Physics::RigidBody>(mBallEntity).velocity =
        glm::vec3(kBallSpeed * 0.6f, kBallSpeed * 0.8f, 0.0f);
    mBallRotation = 0.0f;
    mBallRotationSpeed = 5.0f; // Initial rotation speed
    if (mBall)
      mBall->setCenter(
          *mSpritePipeline,
          glm::vec2(mPaddleX, kPaddleY + kPaddleSize.y * 0.5f + kBallSize.y));
  }

  /// @brief Start a fresh round - all bricks alive, lives/score reset,
  ///        ball/paddle centered
  void resetRound() {
    mLives = 3;
    mScore = 0;
    mRoundOver = false;
    mWon = false;

    // Revive every brick's collider - a broken brick only ever had its
    // AABBCollider removed (see the collision callback in onAttach()), never
    // destroyed, so re-emplacing is all that's needed (Registry::emplace<T>()
    // is documented safe to call whether or not the entity already has one).
    auto &registry = mWorld.registry();
    glm::vec3 brickHalfExtents(kBrickSize.x * 0.5f, kBrickSize.y * 0.5f,
                               kColliderZHalfExtent);
    for (std::size_t i = 0; i < mBrickEntities.size(); ++i) {
      mBrickAlive[i] = true;
      registry.emplace<Aello::Physics::AABBCollider>(mBrickEntities[i],
                                                     brickHalfExtents);
    }

    mPaddleX = kWorldWidth * 0.5f;
    registry.get<Aello::Physics::Transform>(mPaddleEntity).position =
        glm::vec3(mPaddleX, kPaddleY, 0.0f);
    if (mPaddle)
      mPaddle->setCenter(*mSpritePipeline, glm::vec2(mPaddleX, kPaddleY));
    resetBall();
    updateHudText();
  }

  /// @brief Update the HUD text with current score, lives, and round-end state
  void updateHudText(IRenderer *renderer = nullptr) {
    std::string text = std::format("Score: {}  Lives: {}", mScore, mLives);
    if (mRoundOver)
      text += mWon ? "  -  YOU WIN! Press Enter to restart"
                   : "  -  GAME OVER, press Enter";
    if (renderer && mHud)
      mHud->setText(*renderer, text);
  }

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
  BreakoutLayer(std::shared_ptr<IFontAsset> fontAsset, uint32_t windowWidth,
                uint32_t windowHeight, ResourceManager &resourceManager,
                AudioSystem &audioSystem, AudioSettings &audioSettings)
      : mFontAsset(std::move(fontAsset)), mWindowWidth(windowWidth),
        mWindowHeight(windowHeight), mAudioSystem(audioSystem),
        mAudioSettings(audioSettings),
        mBounceSfx(resourceManager.load<IAudioAsset>("audio/bounce.wav")),
        mBreakSfx(resourceManager.load<IAudioAsset>("audio/break.wav")),
        mLoseSfx(resourceManager.load<IAudioAsset>("audio/lose.wav")),
        mWinSfx(resourceManager.load<IAudioAsset>("audio/win.wav")),
        mSpriteAtlas(resourceManager.load<ITextureAtlasAsset>(
            "atlases/sprite_atlas.xml")),
        mSpriteMaterialAsset(
            resourceManager.load<IMaterialAsset>("materials/sprite.xml")),
        mBrickMaterialAsset(
            resourceManager.load<IMaterialAsset>("materials/brick.xml")),
        mBallTrailEmitterAsset(resourceManager.load<IParticleEmitterAsset>(
            "particle_emitters/ball_trail.xml")),
        mBrickBreakEmitterAssets{
            resourceManager.load<IParticleEmitterAsset>(
                "particle_emitters/brick_break_red.xml"),
            resourceManager.load<IParticleEmitterAsset>(
                "particle_emitters/brick_break_orange.xml"),
            resourceManager.load<IParticleEmitterAsset>(
                "particle_emitters/brick_break_yellow.xml"),
            resourceManager.load<IParticleEmitterAsset>(
                "particle_emitters/brick_break_green.xml"),
            resourceManager.load<IParticleEmitterAsset>(
                "particle_emitters/brick_break_blue.xml"),
        } {}

  void setPaused(bool paused) override {
    mPaused = paused;
    if (paused) {
      mLeftHeld = false;
      mRightHeld = false;
    }
  }

  bool isPaused() const override { return mPaused; }

  void reset() override { resetRound(); }

  void onAttach(IRenderer &renderer) override {
    // Pipelines come from Materials now (see materials/sprite.xml,
    // materials/brick.xml) instead of hand-built PipelineDesc - the two
    // materials' distinct fragment shaders already keep their PipelineDesc
    // hashes apart, so no CullMode salting is needed.
    mSpritePipeline = mSpriteMaterialAsset->instantiate(renderer).pipeline;
    mBrickPipeline = mBrickMaterialAsset->instantiate(renderer).pipeline;

    mOrthoCamera = std::make_shared<OrthographicCamera>(
        0.0f, kWorldWidth, 0.0f, kWorldHeight, 0.1f, 10.0f);
    mOrthoCamera->lookAt(glm::vec3(0.0f, 0.0f, 1.0f),
                         glm::vec3(0.0f, 0.0f, 0.0f));
    setCamera(mOrthoCamera);

    UVRect whiteUV = mSpriteAtlas->getRegion("white");

    mPaddle = std::make_unique<RSprite>(
        mSpritePipeline, glm::vec2(mPaddleX, kPaddleY), kPaddleSize,
        mSpriteAtlas, whiteUV, glm::vec3(0.9f, 0.9f, 0.95f));
    mPaddle->onInit(renderer);

    mBall = std::make_unique<RSprite>(
        mSpritePipeline, glm::vec2(mPaddleX, kPaddleY + 1.0f), kBallSize,
        mSpriteAtlas, whiteUV, glm::vec3(1.0f, 0.6f, 0.2f));
    mBall->onInit(renderer);

    // Hand-built (see mParticlePipelineDesc's own doc comment on why a
    // Material can't express this) - CullMode::None/depthWrite=false mirror
    // AelloTest::ParticleDemoLayer's own particle pipeline exactly.
    // BlendMode::Additive is hardcoded rather than read from one emitter
    // asset's own data, since it must match EVERY particle asset this shared
    // pipeline draws (the trail AND all 5 brick-break bursts).
    auto particleVertexShader = renderer.loadShader(
        IShader::Stage::Vertex, "shaders/particle_vert.spv");
    auto particleFragmentShader = renderer.loadShader(
        IShader::Stage::Fragment, "shaders/particle_frag.spv");
    mParticlePipelineDesc = PipelineDesc{}
                                .withShader(particleVertexShader)
                                .withShader(particleFragmentShader)
                                .withBlendMode(BlendMode::Additive)
                                .withCullMode(CullMode::None)
                                .withDepthWrite(false)
                                .withInstanceAttributeCount(3);
    mParticlePipeline = renderer.getPipeline(mParticlePipelineDesc);
    if (not mParticlePipeline)
      mParticlePipeline = renderer.createPipeline(mParticlePipelineDesc);

    // See mParticleTexture's own doc comment - bound ONCE, here, for the
    // whole layer's lifetime, rather than letting each particle emitter
    // create/own its own (which is what caused this layer's real
    // dangling-descriptor Vulkan validation errors/device-lost hang before
    // this fix).
    mParticleTexture =
        mBallTrailEmitterAsset->getData()->textureAsset->instantiate(
            *mParticlePipeline, "diffuseTexture", ITexture::Filter::Linear);

    mBallTrail = std::make_unique<RParticleEmitter>(
        mParticlePipelineDesc, glm::vec3(mPaddleX, kPaddleY + 1.0f, 0.0f),
        mBallTrailEmitterAsset);
    mBallTrail->onInitSharedTexture(renderer);

    using namespace Aello::Physics;

    mBallEntity = mWorld.registry().create();
    mWorld.registry().emplace<Transform>(
        mBallEntity, glm::vec3(mPaddleX, kPaddleY + 1.0f, 0.0f));
    RigidBody ballBody;
    ballBody.restitution = 1.0f;
    ballBody.useGravity = false;
    mWorld.registry().emplace<RigidBody>(mBallEntity, ballBody);
    mWorld.registry().emplace<AABBCollider>(
        mBallEntity, glm::vec3(kBallSize.x * 0.5f, kBallSize.y * 0.5f,
                               kColliderZHalfExtent));

    mPaddleEntity = mWorld.registry().create();
    mWorld.registry().emplace<Transform>(mPaddleEntity,
                                         glm::vec3(mPaddleX, kPaddleY, 0.0f));
    mWorld.registry().emplace<RigidBody>(mPaddleEntity, staticBouncyBody());
    mWorld.registry().emplace<AABBCollider>(
        mPaddleEntity, glm::vec3(kPaddleSize.x * 0.5f, kPaddleSize.y * 0.5f,
                                 kColliderZHalfExtent));

    // Left/right/ceiling only - no floor. "Ball lost" is manual game logic
    // (see onUpdate()), not a physical bounce. Signs verified by tracing
    // collideAABBPlane()'s normal-flip and resolve()'s impulse through a
    // left-wall hit: PlaneCollider's normal always points INTO free space,
    // away from the solid side (matching PhysicsDemoLayer's own ground plane
    // convention - normal (0,1,0), distance 0, for a floor at y=0).
    Entity leftWall = mWorld.registry().create();
    mWorld.registry().emplace<PlaneCollider>(leftWall,
                                             glm::vec3(1.0f, 0.0f, 0.0f), 0.0f);
    mWorld.registry().emplace<RigidBody>(leftWall, staticBouncyBody());

    Entity rightWall = mWorld.registry().create();
    mWorld.registry().emplace<PlaneCollider>(
        rightWall, glm::vec3(-1.0f, 0.0f, 0.0f), -kWorldWidth);
    mWorld.registry().emplace<RigidBody>(rightWall, staticBouncyBody());

    Entity ceiling = mWorld.registry().create();
    mWorld.registry().emplace<PlaneCollider>(
        ceiling, glm::vec3(0.0f, -1.0f, 0.0f), -kWorldHeight);
    mWorld.registry().emplace<RigidBody>(ceiling, staticBouncyBody());

    float totalBrickWidth =
        kBrickCols * kBrickSize.x + (kBrickCols - 1) * kBrickGap;
    float startX = (kWorldWidth - totalBrickWidth) * 0.5f + kBrickSize.x * 0.5f;
    mBricks.reserve(kBrickCols * kBrickRows);
    mBrickEntities.reserve(kBrickCols * kBrickRows);
    mBrickAlive.assign(kBrickCols * kBrickRows, true);
    mBrickBaseColors.reserve(kBrickCols * kBrickRows);
    for (int row = 0; row < kBrickRows; ++row) {
      glm::vec3 rowColor;
      switch (row) {
      case 0:
        rowColor = glm::vec3(0.95f, 0.2f, 0.2f);
        break; // Red - bass
      case 1:
        rowColor = glm::vec3(0.95f, 0.6f, 0.1f);
        break; // Orange
      case 2:
        rowColor = glm::vec3(0.9f, 0.9f, 0.2f);
        break; // Yellow - mids
      case 3:
        rowColor = glm::vec3(0.2f, 0.8f, 0.3f);
        break; // Green
      default:
        rowColor = glm::vec3(0.3f, 0.5f, 0.95f);
        break; // Blue - treble
      }
      float y =
          kBrickTopY - static_cast<float>(row) * (kBrickSize.y + kBrickGap);
      for (int col = 0; col < kBrickCols; ++col) {
        float x = startX + static_cast<float>(col) * (kBrickSize.x + kBrickGap);
        mBrickBaseColors.push_back(rowColor);
        auto brick = std::make_unique<RSprite>(mBrickPipeline, glm::vec2(x, y),
                                               kBrickSize, mSpriteAtlas,
                                               whiteUV, rowColor);
        brick->onInit(renderer);
        brick->setRenderScale(*mBrickPipeline,
                              1.5f); // Extend rendering for glow
        mBricks.push_back(std::move(brick));

        std::size_t brickIndex = mBrickEntities.size();
        Entity brickEntity = mWorld.registry().create();
        mWorld.registry().emplace<Transform>(brickEntity,
                                             glm::vec3(x, y, 0.0f));
        mWorld.registry().emplace<RigidBody>(brickEntity, staticBouncyBody());
        mWorld.registry().emplace<AABBCollider>(
            brickEntity, glm::vec3(kBrickSize.x * 0.5f, kBrickSize.y * 0.5f,
                                   kColliderZHalfExtent));
        mWorld.registry().emplace<BrickTag>(brickEntity, BrickTag{brickIndex});
        mBrickEntities.push_back(brickEntity);
      }
    }

    mHud = std::make_unique<ScreenTextLabel>(
        renderer, *mFontAsset, "Score: 0  Lives: 3", glm::vec2(20.0f, 20.0f),
        mWindowWidth, mWindowHeight);

    // Fires once per resolved contact pair, AFTER resolve() already applied
    // the generic elastic bounce. Static-vs-static pairs (harmless side effect
    // of every static body now needing a RigidBody for its restitution - see
    // staticBouncyBody()'s own doc comment) never reach here at all since
    // resolve() itself skips them (totalInvMass<=0) before this callback fires.
    mWorld.setOnCollision([this](Entity a, Entity b) {
      Entity other;
      if (a == mBallEntity)
        other = b;
      else if (b == mBallEntity)
        other = a;
      else
        return;

      auto &registry = mWorld.registry();
      auto &ballBody = registry.get<RigidBody>(mBallEntity);

      if (other == mPaddleEntity) {
        float ballX = registry.get<Transform>(mBallEntity).position.x;
        float paddleHalf = kPaddleSize.x * 0.5f;
        // Hit offset from paddle center steers the bounce angle - hitting the
        // edge sends the ball off at a sharper angle than hitting dead center.
        float offset = (ballX - mPaddleX) / paddleHalf;
        ballBody.velocity.x = offset * kBallSpeed * 0.8f;
        // resolve() picks whichever axis (x or y) has the shallowest overlap
        // as the bounce axis - a corner/edge paddle hit can pick x, leaving y
        // untouched (still falling). Without this, the ball could fall
        // straight through the paddle after such a hit.
        ballBody.velocity.y = std::abs(ballBody.velocity.y);
        mBallRotationSpeed = 5.0f + std::abs(offset) * 8.0f;
        mAudioSystem.play(*mBounceSfx, mAudioSettings.sfxVolume);
        return;
      }

      if (auto *tag = registry.tryGet<BrickTag>(other)) {
        std::size_t i = tag->index;
        if (not mBrickAlive[i])
          return; // defensive - shouldn't happen once deactivated
        mBrickAlive[i] = false;
        mScore += 10;
        mBallRotationSpeed =
            -mBallRotationSpeed; // Reverse rotation on brick hit
        mAudioSystem.play(*mBreakSfx, mAudioSettings.sfxVolume);
        // mFrameRenderer is only null if a brick somehow breaks before this
        // layer's first onUpdate() - never happens in practice, but this
        // callback has no other way to reach an IRenderer& (see
        // mFrameRenderer's own doc comment).
        if (mFrameRenderer) {
          std::size_t row = i / static_cast<std::size_t>(kBrickCols);
          mParticleBursts.spawn(*mFrameRenderer, mParticlePipelineDesc,
                                glm::vec3(mBricks[i]->getCenter(), 0.0f),
                                mBrickBreakEmitterAssets[row]);
        }
        // Deactivate rather than destroy() - resetRound() just re-emplaces
        // this later, no entity recreation/handle churn needed.
        registry.remove<AABBCollider>(other);
        return;
      }

      // Otherwise: a wall - resolve() already applied the correct reflection.
      mBallRotationSpeed = -mBallRotationSpeed;
      mAudioSystem.play(*mBounceSfx, mAudioSettings.sfxVolume);
    });

    resetBall();
  }

  void onDetach() override {}

  void onDestroy(IRenderer &renderer) override {
    if (mPaddle)
      mPaddle->onDestroy(renderer);
    if (mBall)
      mBall->onDestroy(renderer);
    for (auto &brick : mBricks) {
      if (brick)
        brick->onDestroy(renderer);
    }
    if (mHud)
      mHud->onDestroy(renderer);
    if (mBallTrail)
      mBallTrail->onDestroy(renderer);
    mParticleBursts.destroyAll(renderer);
  }

  void onRender(IRenderer &renderer) override {
    // Render paddle and ball with solid sprite shader
    mSpritePipeline->bind(renderer);
    pushCameraTo(*mSpritePipeline);
    mPaddle->onRender(*mSpritePipeline);
    mBall->onRender(*mSpritePipeline);
    mSpritePipeline->unbind(renderer);

    // Render bricks with glow shader
    mBrickPipeline->bind(renderer);
    pushCameraTo(*mBrickPipeline);
    for (const auto [index, brick] : mBricks | std::views::enumerate) {
      if (mBrickAlive[index]) {
        brick->onRender(*mBrickPipeline);
      }
    }
    mBrickPipeline->unbind(renderer);

    // Render the ball trail and any in-flight brick-break bursts on top of
    // everything else.
    mParticlePipeline->bind(renderer);
    pushCameraTo(*mParticlePipeline);
    mBallTrail->onRender(*mParticlePipeline);
    mParticleBursts.render(*mParticlePipeline);
    mParticlePipeline->unbind(renderer);

    mHud->onRender(renderer);
  }

  void onUpdate(float deltaTime, IRenderer &renderer) override {
    if (mPaused)
      return;
    if (mRoundOver)
      return;

    // Get audio spectrum heavily weighted toward bass frequencies
    std::vector<float> spectrum = mAudioSystem.getSpectrum(16);

    // Process music-reactive glow for each brick
    for (size_t i = 0; i < mBricks.size(); ++i) {
      if (!mBrickAlive[i])
        continue;

      int row = static_cast<int>(i / kBrickCols);
      int col = static_cast<int>(i % kBrickCols);

      // Sample bass-heavy frequencies (lower bins = bass, higher = treble)
      // Row 0 (red) gets bass (bins 0-2), row 4 (blue) gets high-mids (bins
      // 8-10)
      float spectrumValue = 0.0f;
      int binStart = row * 2;
      int binEnd = binStart + 3;
      for (int b = binStart;
           b < binEnd && b < static_cast<int>(spectrum.size()); ++b) {
        spectrumValue += spectrum[b];
      }
      spectrumValue /= 3.0f; // Average the bins

      // Add per-brick variation based on position (simple hash)
      float variation = std::sin(static_cast<float>(col) * 0.7f +
                                 static_cast<float>(row) * 1.3f) *
                            0.5f +
                        0.5f;
      float brickPhase = variation * 0.4f + 0.8f; // Range: 0.8 to 1.2

      // Combine spectrum with variation for unique per-brick response
      float glowIntensity = spectrumValue * brickPhase;

      // Strongly emphasize bass response (row 0 gets 3x, row 4 gets 0.2x)
      float bassEmphasis =
          3.0f -
          (static_cast<float>(row) / static_cast<float>(kBrickRows - 1)) * 2.8f;
      glowIntensity *= bassEmphasis;

      mBricks[i]->setGlowIntensity(*mBrickPipeline, glowIntensity);
    }

    // Update ball rotation continuously
    mBallRotation += mBallRotationSpeed * deltaTime;
    mBall->setRotation(*mSpritePipeline, mBallRotation);

    mPaddleX +=
        (static_cast<float>(mRightHeld) - static_cast<float>(mLeftHeld)) *
        kPaddleSpeed * deltaTime;
    float paddleHalf = kPaddleSize.x * 0.5f;
    mPaddleX = glm::clamp(mPaddleX, paddleHalf, kWorldWidth - paddleHalf);
    mPaddle->setCenter(*mSpritePipeline, glm::vec2(mPaddleX, kPaddleY));

    using namespace Aello::Physics;

    // Write this frame's paddle position into physics BEFORE step() - step()
    // calls detect() internally, which must see this frame's position, not
    // last frame's (stale-by-one-frame collision otherwise).
    mWorld.registry().get<Transform>(mPaddleEntity).position =
        glm::vec3(mPaddleX, kPaddleY, 0.0f);

    // Steps integration/collision detection/resolution, then fires
    // mOnCollision (set in onAttach()) once per resolved pair - paddle
    // steering, brick destruction/scoring, and bounce SFX all happen there.
    // mFrameRenderer is set immediately before this call (not earlier - see
    // its own doc comment) since it's only ever read from inside that
    // callback, synchronously during this exact step() call.
    mFrameRenderer = &renderer;
    mWorld.step(deltaTime);
    mFrameRenderer = nullptr;

    // A copy, not a reference - resetBall() below (on the ballLost path)
    // writes straight into this same Transform, and there's no need for this
    // local to observe that write.
    glm::vec3 ballPosition =
        mWorld.registry().get<Transform>(mBallEntity).position;
    mBall->setCenter(*mSpritePipeline,
                     glm::vec2(ballPosition.x, ballPosition.y));

    mBallTrail->setCenter(glm::vec3(ballPosition.x, ballPosition.y, 0.0f));
    mBallTrail->onUpdate(deltaTime, *mParticlePipeline);
    mParticleBursts.update(deltaTime, renderer, *mParticlePipeline);

    // No physical floor/wall for this - hitting the bottom is game logic
    // (lose a life), not a bounce. See onAttach()'s wall setup.
    bool ballLost = ballPosition.y - kBallSize.y * 0.5f < 0.0f;

    if (ballLost) {
      mLives -= 1;
      if (mLives <= 0) {
        mRoundOver = true;
        mWon = false;
        mAudioSystem.play(*mLoseSfx, mAudioSettings.sfxVolume);
      } else {
        resetBall();
      }
    }

    bool anyBrickAlive = false;
    for (bool alive : mBrickAlive) {
      if (alive) {
        anyBrickAlive = true;
        break;
      }
    }
    if (not anyBrickAlive) {
      mRoundOver = true;
      mWon = true;
      mAudioSystem.play(*mWinSfx, mAudioSettings.sfxVolume);
    }

    updateHudText(&renderer);
  }

  bool onKeyboard(const KeyboardEvent &event) override {
    int key = event.getKey();
    int action = event.getAction();

    if (key == GLFW_KEY_ENTER && action == GLFW_PRESS && mRoundOver) {
      resetRound();
      return true;
    }

    if (key == GLFW_KEY_LEFT) {
      mLeftHeld = (action != GLFW_RELEASE);
      return true;
    }
    if (key == GLFW_KEY_RIGHT) {
      mRightHeld = (action != GLFW_RELEASE);
      return true;
    }
    return false;
  }
};

} // namespace Aello
