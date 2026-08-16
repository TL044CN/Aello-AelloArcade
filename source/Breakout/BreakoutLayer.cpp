/**
 * @file BreakoutLayer.cpp
 * @author Shodan
 * @brief A small, self-contained Breakout game mode
 * @version 0.1
 * @date 2026-08-12
 *
 * @copyright Copyright (c) 2026
 *
 */

#include "Breakout/BreakoutLayer.hpp"

#include <Aello/Resource/ITextureAsset.hpp>

#include <Aello_Physics/Components/Colliders.hpp>
#include <Aello_Physics/Components/RigidBody.hpp>

#include <GLFW/glfw3.h>

#include <cmath>
#include <format>
#include <ranges>

namespace Aello {

Aello::Physics::RigidBody BreakoutLayer::staticBouncyBody() {
    Aello::Physics::RigidBody body;
    body.inverseMass = 0.0f;
    body.restitution = 1.0f;
    body.useGravity = false;
    return body;
}

void BreakoutLayer::updateHudText(IRenderer* renderer) {
    std::string text = std::format("Score: {}  Lives: {}", mScore, mLives);
    if (mRoundOver) text += mWon ? "  -  YOU WIN! Press Enter to restart" : "  -  GAME OVER, press Enter";
    if (renderer && mHud) mHud->setText(*renderer, text);
}

void BreakoutLayer::resetRound() {
    mLives = 3;
    mScore = 0;
    mRoundOver = false;
    mWon = false;

    glm::vec3 brickHalfExtents(ceBrickSize.x * 0.5f, ceBrickSize.y * 0.5f, ceColliderZHalfExtent);
    for (auto& brick : mBricks) {
        brick->reset(*mBrickPipeline, mWorld, brickHalfExtents);
    }

    mPaddle->reset(*mSpritePipeline, mWorld, ceWorldWidth * 0.5f);
    mBall->reset(mWorld, mPaddle->centerX(), mPaddle->topY());
    updateHudText();
}

BreakoutLayer::BreakoutLayer(std::shared_ptr<IFontAsset> fontAsset, uint32_t windowWidth, uint32_t windowHeight,
                             ResourceManager& resourceManager, AudioSystem& audioSystem, AudioSettings& audioSettings)
    : mFontAsset(std::move(fontAsset)), mWindowWidth(windowWidth), mWindowHeight(windowHeight),
      mAudioSystem(audioSystem), mAudioSettings(audioSettings),
      mBounceSfx(resourceManager.load<IAudioAsset>("audio/bounce.wav")),
      mBreakSfx(resourceManager.load<IAudioAsset>("audio/break.wav")),
      mLoseSfx(resourceManager.load<IAudioAsset>("audio/lose.wav")),
      mWinSfx(resourceManager.load<IAudioAsset>("audio/win.wav")),
      mSpriteAtlas(resourceManager.load<ITextureAtlasAsset>("atlases/sprite_atlas.xml")),
      mSpriteMaterialAsset(resourceManager.load<IMaterialAsset>("materials/sprite.xml")),
      mBrickMaterialAsset(resourceManager.load<IMaterialAsset>("materials/brick.xml")),
      mBallTrailEmitterAsset(resourceManager.load<IParticleEmitterAsset>("particle_emitters/ball_trail.xml")),
      mBrickBreakEmitterAsset(resourceManager.load<IParticleEmitterAsset>("particle_emitters/brick_break.xml")) {}

void BreakoutLayer::setPaused(bool paused) {
    mPaused = paused;
    if (paused && mPaddle) {
        mPaddle->setMovingLeft(false);
        mPaddle->setMovingRight(false);
    }
}

void BreakoutLayer::onAttach(IRenderer& renderer) {
    // Pipelines come from Materials now (see materials/sprite.xml,
    // materials/brick.xml) instead of hand-built PipelineDesc - the two
    // materials' distinct fragment shaders already keep their PipelineDesc
    // hashes apart, so no CullMode salting is needed.
    mSpritePipeline = mSpriteMaterialAsset->instantiate(renderer).pipeline;
    mBrickPipeline = mBrickMaterialAsset->instantiate(renderer).pipeline;

    mOrthoCamera = std::make_shared<OrthographicCamera>(0.0f, ceWorldWidth, 0.0f, ceWorldHeight, 0.1f, 10.0f);
    mOrthoCamera->lookAt(glm::vec3(0.0f, 0.0f, 1.0f), glm::vec3(0.0f, 0.0f, 0.0f));
    setCamera(mOrthoCamera);

    UVRect whiteUV = mSpriteAtlas->getRegion("white");
    for (int state = 0; state < ceBrickRows; ++state) {
        mBrickStateUVs[state] = mSpriteAtlas->getRegion(std::format("brick.state.{}", state));
    }

    float paddleStartX = ceWorldWidth * 0.5f;

    mPaddle =
        std::make_unique<Breakout::Paddle>(mSpritePipeline, mSpriteAtlas, whiteUV, glm::vec2(paddleStartX, cePaddleY),
                                           cePaddleSize, glm::vec3(0.9f, 0.9f, 0.95f), cePaddleSpeed, ceWorldWidth);
    mPaddle->onInit(renderer);

    mBall = std::make_unique<Breakout::Ball>(mSpritePipeline, mSpriteAtlas, whiteUV,
                                             glm::vec2(paddleStartX, cePaddleY + 1.0f), ceBallSize, ceBallColor,
                                             ceBallSpeed);
    mBall->onInit(renderer);

    // Hand-built (see mParticlePipelineDesc's own doc comment on why a
    // Material can't express this) - CullMode::None/depthWrite=false mirror
    // AelloTest::ParticleDemoLayer's own particle pipeline exactly.
    // BlendMode::Additive is hardcoded rather than read from one emitter
    // asset's own data, since it must match EVERY particle asset this shared
    // pipeline draws (the trail AND every brick-break burst).
    auto particleVertexShader = renderer.loadShader(IShader::Stage::Vertex, "shaders/particle_vert.spv");
    auto particleFragmentShader = renderer.loadShader(IShader::Stage::Fragment, "shaders/particle_frag.spv");
    mParticlePipelineDesc = PipelineDesc{}
                                .withShader(particleVertexShader)
                                .withShader(particleFragmentShader)
                                .withBlendMode(BlendMode::Additive)
                                .withCullMode(CullMode::None)
                                .withDepthWrite(false)
                                .withInstanceAttributeCount(3);
    mParticlePipeline = renderer.getPipeline(mParticlePipelineDesc);
    if (not mParticlePipeline) mParticlePipeline = renderer.createPipeline(mParticlePipelineDesc);

    // See mParticleTexture's own doc comment - bound ONCE, here, for the
    // whole layer's lifetime, rather than letting each particle emitter
    // create/own its own (which is what caused this layer's real
    // dangling-descriptor Vulkan validation errors/device-lost hang before
    // this fix).
    mParticleTexture = mBallTrailEmitterAsset->getData()->textureAsset->instantiate(
        *mParticlePipeline, "diffuseTexture", ITexture::Filter::Linear);

    mBallTrail = std::make_unique<RParticleEmitter>(
        mParticlePipelineDesc, glm::vec3(paddleStartX, cePaddleY + 1.0f, 0.0f), mBallTrailEmitterAsset,
        ITexture::Filter::Linear, glm::vec4(ceBallColor, 1.0f));
    mBallTrail->onInitSharedTexture(renderer);

    using namespace Aello::Physics;

    mPaddle->attachPhysics(mWorld, glm::vec3(cePaddleSize.x * 0.5f, cePaddleSize.y * 0.5f, ceColliderZHalfExtent));
    mBall->attachPhysics(mWorld, glm::vec3(ceBallSize.x * 0.5f, ceBallSize.y * 0.5f, ceColliderZHalfExtent));

    // Left/right/ceiling only - no floor. "Ball lost" is manual game logic
    // (see onUpdate()), not a physical bounce. Signs verified by tracing
    // collideAABBPlane()'s normal-flip and resolve()'s impulse through a
    // left-wall hit: PlaneCollider's normal always points INTO free space,
    // away from the solid side (matching PhysicsDemoLayer's own ground plane
    // convention - normal (0,1,0), distance 0, for a floor at y=0).
    Entity leftWall = mWorld.registry().create();
    mWorld.registry().emplace<PlaneCollider>(leftWall, glm::vec3(1.0f, 0.0f, 0.0f), 0.0f);
    mWorld.registry().emplace<RigidBody>(leftWall, staticBouncyBody());

    Entity rightWall = mWorld.registry().create();
    mWorld.registry().emplace<PlaneCollider>(rightWall, glm::vec3(-1.0f, 0.0f, 0.0f), -ceWorldWidth);
    mWorld.registry().emplace<RigidBody>(rightWall, staticBouncyBody());

    Entity ceiling = mWorld.registry().create();
    mWorld.registry().emplace<PlaneCollider>(ceiling, glm::vec3(0.0f, -1.0f, 0.0f), -ceWorldHeight);
    mWorld.registry().emplace<RigidBody>(ceiling, staticBouncyBody());

    float totalBrickWidth = ceBrickCols * ceBrickSize.x + (ceBrickCols - 1) * ceBrickGap;
    float startX = (ceWorldWidth - totalBrickWidth) * 0.5f + ceBrickSize.x * 0.5f;
    mBricks.reserve(ceBrickCols * ceBrickRows);

    std::vector<UVRect> brickStateUVs(mBrickStateUVs.begin(), mBrickStateUVs.end());
    glm::vec3 brickHalfExtents(ceBrickSize.x * 0.5f, ceBrickSize.y * 0.5f, ceColliderZHalfExtent);

    for (int row = 0; row < ceBrickRows; ++row) {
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
        float y = ceBrickTopY - static_cast<float>(row) * (ceBrickSize.y + ceBrickGap);
        for (int col = 0; col < ceBrickCols; ++col) {
            float x = startX + static_cast<float>(col) * (ceBrickSize.x + ceBrickGap);

            auto brick = std::make_unique<Breakout::Brick>(mBrickPipeline, mSpriteAtlas, brickStateUVs, glm::vec2(x, y),
                                                           ceBrickSize, rowColor, static_cast<uint8_t>(row + 1));
            brick->onInit(renderer);
            brick->setRenderScale(*mBrickPipeline, 1.5f); // Extend rendering for glow
            brick->attachPhysics(mWorld, brickHalfExtents);
            brick->setOnBreak([this](Breakout::Brick& b) {
                mScore += 10;
                mBall->bounceOffSurface();
                if (mFrameRenderer) {
                    mParticleBursts.spawn(*mFrameRenderer, mParticlePipelineDesc, glm::vec3(b.getCenter(), 0.0f),
                                          mBrickBreakEmitterAsset, glm::vec4(b.baseColor(), 1.0f));
                }
                mAudioSystem.play(*mBreakSfx, mAudioSettings.sfxVolume);
            });
            mBricks.push_back(std::move(brick));
        }
    }

    mHud = std::make_unique<ScreenTextLabel>(renderer, *mFontAsset, "Score: 0  Lives: 3", glm::vec2(20.0f, 20.0f),
                                             mWindowWidth, mWindowHeight);

    // Fires once per resolved contact pair, AFTER resolve() already applied
    // the generic elastic bounce. Static-vs-static pairs (harmless side effect
    // of every static body now needing a RigidBody for its restitution - see
    // staticBouncyBody()'s own doc comment) never reach here at all since
    // resolve() itself skips them (totalInvMass<=0) before this callback fires.
    mWorld.setOnCollision([this](Entity a, Entity b) {
        Entity other;
        if (a == mBall->entity())
            other = b;
        else if (b == mBall->entity())
            other = a;
        else
            return;

        auto& registry = mWorld.registry();

        if (other == mPaddle->entity()) {
            mBall->bounceOffPaddle(mWorld, mPaddle->centerX(), mPaddle->halfWidth());
            mAudioSystem.play(*mBounceSfx, mAudioSettings.sfxVolume);
            return;
        }

        if (auto* ref = registry.tryGet<Breakout::BrickRef>(other)) {
            bool broke = ref->brick->onHit(*mBrickPipeline, mWorld);
            if (broke) return;
        }

        mBall->bounceOffSurface();
        mAudioSystem.play(*mBounceSfx, mAudioSettings.sfxVolume);
    });

    mBall->reset(mWorld, mPaddle->centerX(), mPaddle->topY());
}

void BreakoutLayer::onDestroy(IRenderer& renderer) {
    if (mPaddle) mPaddle->onDestroy(renderer);
    if (mBall) mBall->onDestroy(renderer);
    for (auto& brick : mBricks) {
        if (brick) brick->onDestroy(renderer);
    }
    if (mHud) mHud->onDestroy(renderer);
    if (mBallTrail) mBallTrail->onDestroy(renderer);
    mParticleBursts.destroyAll(renderer);
}

void BreakoutLayer::onRender(IRenderer& renderer) {
    // Render paddle and ball with solid sprite shader
    mSpritePipeline->bind(renderer);
    pushCameraTo(*mSpritePipeline);
    mPaddle->onRender(*mSpritePipeline);
    mBall->onRender(*mSpritePipeline);
    mSpritePipeline->unbind(renderer);

    // Render bricks with glow shader
    mBrickPipeline->bind(renderer);
    pushCameraTo(*mBrickPipeline);
    for (auto& brick : mBricks) {
        if (brick->isAlive()) {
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

void BreakoutLayer::onUpdate(float deltaTime, IRenderer& renderer) {
    if (mPaused) return;
    if (mRoundOver) return;

    // Get audio spectrum heavily weighted toward bass frequencies
    std::vector<float> spectrum = mAudioSystem.getSpectrum(16);

    // Process music-reactive glow for each brick
    for (const auto [index, brick] : mBricks | std::views::enumerate) {
        if (not brick->isAlive()) continue;

        int row = static_cast<int>(index / ceBrickCols);
        int col = static_cast<int>(index % ceBrickCols);

        // Sample bass-heavy frequencies (lower bins = bass, higher = treble)
        // Row 0 (red) gets bass (bins 0-2), row 4 (blue) gets high-mids (bins
        // 8-10)
        float spectrumValue = 0.0f;
        int binStart = row * 2;
        int binEnd = binStart + 3;
        for (int b = binStart; b < binEnd && b < static_cast<int>(spectrum.size()); ++b) {
            spectrumValue += spectrum[b];
        }
        spectrumValue /= 3.0f; // Average the bins

        // Add per-brick variation based on position (simple hash)
        float variation = std::sin(static_cast<float>(col) * 0.7f + static_cast<float>(row) * 1.3f) * 0.5f + 0.5f;
        float brickPhase = variation * 0.4f + 0.8f; // Range: 0.8 to 1.2

        // Combine spectrum with variation for unique per-brick response
        float glowIntensity = spectrumValue * brickPhase;

        // Strongly emphasize bass response (row 0 gets 3x, row 4 gets 0.2x)
        float bassEmphasis = 3.0f - (static_cast<float>(row) / static_cast<float>(ceBrickRows - 1)) * 2.8f;
        glowIntensity *= bassEmphasis;

        brick->setGlowIntensity(*mBrickPipeline, glowIntensity);
    }

    // Update ball spin continuously
    mBall->updateRotation(*mSpritePipeline, deltaTime);

    // Advances the paddle from its current held-key state and writes the
    // result into both physics and its own sprite - see Paddle::update()'s
    // own doc comment on why this happens BEFORE mWorld.step() below.
    mPaddle->update(deltaTime, *mSpritePipeline, mWorld);

    // Steps integration/collision detection/resolution, then fires the
    // physics world's collision callback (set in onAttach()) once per
    // resolved pair - paddle steering, brick destruction/scoring, and bounce
    // SFX all happen there. mFrameRenderer is set immediately before this
    // call (not earlier - see its own doc comment) since it's only ever read
    // from a broken brick's onBreak callback, synchronously during this
    // exact step() call.
    mFrameRenderer = &renderer;
    mWorld.step(deltaTime);
    mFrameRenderer = nullptr;

    // mBall's own sprite center is already in sync with physics by now (see
    // Ball::attachPhysics()'s RenderSync callback) - this is purely a read,
    // for the trail/lose-life checks below.
    glm::vec2 ballCenter = mBall->getCenter();

    mBallTrail->setCenter(glm::vec3(ballCenter, 0.0f));
    mBallTrail->onUpdate(deltaTime, *mParticlePipeline);
    mParticleBursts.update(deltaTime, renderer, *mParticlePipeline);

    // No physical floor/wall for this - hitting the bottom is game logic
    // (lose a life), not a bounce. See onAttach()'s wall setup.
    bool ballLost = mBall->isBelow(0.0f);

    if (ballLost) {
        mLives -= 1;
        if (mLives <= 0) {
            mRoundOver = true;
            mWon = false;
            mAudioSystem.play(*mLoseSfx, mAudioSettings.sfxVolume);
        } else {
            mBall->reset(mWorld, mPaddle->centerX(), mPaddle->topY());
        }
    }

    bool anyBrickAlive = false;
    for (const auto& brick : mBricks) {
        if (brick->isAlive()) {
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

bool BreakoutLayer::onKeyboard(const KeyboardEvent& event) {
    int key = event.getKey();
    int action = event.getAction();

    if (key == GLFW_KEY_ENTER && action == GLFW_PRESS && mRoundOver) {
        resetRound();
        return true;
    }

    if (key == GLFW_KEY_LEFT) {
        if (mPaddle) mPaddle->setMovingLeft(action != GLFW_RELEASE);
        return true;
    }
    if (key == GLFW_KEY_RIGHT) {
        if (mPaddle) mPaddle->setMovingRight(action != GLFW_RELEASE);
        return true;
    }
    return false;
}

} // namespace Aello
