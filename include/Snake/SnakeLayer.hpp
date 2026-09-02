/**
 * @file SnakeLayer.hpp
 * @author Shodan
 * @brief A small, self-contained Snake game mode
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
#include <Aello/Renderer/Renderables/SpriteRenderable.hpp>

#include <Aello/Platform/Vulkan/VulkanOrthographicCamera.hpp>
#include <Aello/Core/AudioSystem.hpp>
#include <Aello/Event/KeyboardEvent.hpp>
#include <Aello/Renderer/IRenderer.hpp>
#include <Aello/Renderer/PipelineDesc.hpp>
#include <Aello/Renderer/Renderables/ScreenTextLabel.hpp>
#include <Aello/Resource/IAudioAsset.hpp>
#include <Aello/Resource/IFontAsset.hpp>
#include <Aello/Resource/IMaterialAsset.hpp>
#include <Aello/Resource/IParticleEmitterAsset.hpp>
#include <Aello/Resource/ITextureAsset.hpp>
#include <Aello/Resource/ITextureAtlasAsset.hpp>
#include <Aello/Resource/ResourceManager.hpp>

#include <GLFW/glfw3.h>
#include <glm/glm.hpp>

#include <deque>
#include <format>
#include <memory>
#include <random>
#include <vector>

namespace Aello {

/// @brief Snake: grid-based, fixed-tick movement, arrow keys queue the next
///        direction, grows on eating food, dies on wall/self collision -
///        restart on Enter
class SnakeLayer : public IPausableLayer {
private:
    static constexpr int ceGridCols = 20;
    static constexpr int ceGridRows = 15;
    static constexpr float ceCellSize = 1.0f;
    static constexpr float ceTickInterval = 0.15f;
    static constexpr size_t ceMaxSnakeLength = 64;
    /// @brief Fruit-eat burst tint - see step()'s own mParticleBursts.spawn()
    ///        call and particle_emitters/fruit_eat.xml's own doc comment on why
    ///        this is a bright gold rather than the fruit sprite's own red.
    static constexpr glm::vec3 ceFruitEatColor{1.0f, 0.95f, 0.5f};

    std::shared_ptr<IFontAsset> mFontAsset;
    uint32_t mWindowWidth;
    uint32_t mWindowHeight;

    AudioSystem& mAudioSystem;
    AudioSettings& mAudioSettings;
    std::shared_ptr<IAudioAsset> mPickupSfx;
    std::shared_ptr<IAudioAsset> mLoseSfx;

    /// @brief The shared atlas every RSprite in this game samples "white" from
    ///        - this game's flat-tinted look just means sampling a region
    ///        that's always (1,1,1,1), letting the existing `color` tint alone
    ///        determine the visible result. See materials/sprite.xml's
    ///        own doc comment for why this is the same shared atlas
    ///        Breakout/RPG also draw from.
    std::shared_ptr<ITextureAtlasAsset> mSpriteAtlas;

    /// @brief Declarative shader/pipeline-state/texture source for mPipeline -
    ///        see materials/snake_sprite.xml. Loaded here (constructor) rather
    ///        than onAttach() since IMaterialAsset::instantiate() (which needs
    ///        an IRenderer, only available in onAttach()) is the only step that
    ///        actually needs deferring; the asset load itself doesn't.
    std::shared_ptr<IMaterialAsset> mSpriteMaterialAsset;

    /// @brief Burst spawned wherever the snake's head reaches the food cell -
    ///        see particle_emitters/fruit_eat.xml and step()'s own `if (grew)`
    ///        branch.
    std::shared_ptr<IParticleEmitterAsset> mFruitEatEmitterAsset;

    std::shared_ptr<IPipeline> mPipeline;

    /// @brief Hand-built (not Material-XML-driven) - see BreakoutLayer's own
    ///        identically-reasoned mParticlePipelineDesc doc comment.
    PipelineDesc mParticlePipelineDesc;
    std::shared_ptr<IPipeline> mParticlePipeline;
    /// @brief The ONE texture every burst in this layer draws with, bound ONCE
    ///        into mParticlePipeline's single "diffuseTexture" descriptor slot
    ///        and owned here for the whole layer's lifetime - see
    ///        BreakoutLayer's own identically-reasoned mParticleTexture doc
    ///        comment (every burst is initialized via
    ///        RParticleEmitter::onInitSharedTexture() instead of onInit(), so
    ///        none of them ever independently create or destroy a texture
    ///        bound to this shared slot).
    std::unique_ptr<ITexture> mParticleTexture;
    ParticleBurstPool mParticleBursts;

    std::shared_ptr<VulkanOrthographicCamera> mOrthoCamera;

    /// @brief Fixed-size pool of segment sprites, reused rather than
    ///        created/destroyed as the snake grows/restarts - onRender() only
    ///        draws the first mSnake.size() of them, repositioned to match the
    ///        snake's current body cells every tick.
    std::vector<std::unique_ptr<RSprite>> mSegments;
    std::unique_ptr<RSprite> mFood;
    std::unique_ptr<ScreenTextLabel> mHud;

    std::deque<glm::ivec2> mSnake;
    glm::ivec2 mDirection{1, 0};
    glm::ivec2 mPendingDirection{1, 0};
    glm::ivec2 mFoodCell{0, 0};
    float mTickAccumulator = 0.0f;
    int mScore = 0;
    bool mRoundOver = false;
    /// @brief Set from onKeyboard() (Enter, while mRoundOver), consumed by the
    ///        next onUpdate() - resetRound() needs IRenderer&, which onKeyboard()
    ///        doesn't receive, so the actual restart is deferred one frame
    bool mRestartRequested = false;
    bool mPaused = false;

    std::mt19937 mRng{std::random_device{}()};

    glm::vec2 cellCenter(const glm::ivec2& cell) const {
        return glm::vec2((static_cast<float>(cell.x) + 0.5f) * ceCellSize,
                         (static_cast<float>(cell.y) + 0.5f) * ceCellSize);
    }

    bool occupiedBySnake(const glm::ivec2& cell) const {
        for (const auto& segment : mSnake) {
            if (segment == cell) return true;
        }
        return false;
    }

    /// @brief Place food on a random cell not currently occupied by the snake
    /// @details Rejection sampling with a capped attempt count - if the board is
    ///          nearly full (snake occupies almost every cell) this can give up
    ///          and leave food where it was, which in practice only happens once
    ///          the player has all but won.
    void placeFood() {
        std::uniform_int_distribution<int> colDist(0, ceGridCols - 1);
        std::uniform_int_distribution<int> rowDist(0, ceGridRows - 1);
        for (int attempt = 0; attempt < 100; ++attempt) {
            glm::ivec2 candidate(colDist(mRng), rowDist(mRng));
            if (not occupiedBySnake(candidate)) {
                mFoodCell = candidate;
                mFood->setCenter(*mPipeline, cellCenter(mFoodCell));
                return;
            }
        }
    }

    void updateHudText(IRenderer& renderer) {
        std::string text = std::format("Score: {}", mScore);
        if (mRoundOver) text += "  -  GAME OVER, press Enter";
        mHud->setText(renderer, text);
    }

    void resetRound(IRenderer& renderer) {
        mSnake.clear();
        glm::ivec2 start(ceGridCols / 2, ceGridRows / 2);
        mSnake.push_back(start);
        mSnake.push_back(start - glm::ivec2(1, 0));
        mSnake.push_back(start - glm::ivec2(2, 0));
        mDirection = glm::ivec2(1, 0);
        mPendingDirection = mDirection;
        mTickAccumulator = 0.0f;
        mScore = 0;
        mRoundOver = false;
        placeFood();
        syncSegmentSprites();
        updateHudText(renderer);
    }

    /// @brief Reposition the pool's first mSnake.size() sprites to match the
    ///        snake's current body cells - the rest of the pool is simply left
    ///        unrendered
    void syncSegmentSprites() {
        size_t count = std::min(mSnake.size(), mSegments.size());
        for (size_t i = 0; i < count; ++i) {
            mSegments[i]->setCenter(*mPipeline, cellCenter(mSnake[i]));
        }
    }

    void step(IRenderer& renderer) {
        if (mPendingDirection != -mDirection) {
            mDirection = mPendingDirection;
        }

        glm::ivec2 head = mSnake.front() + mDirection;

        if (head.x < 0 || head.x >= ceGridCols || head.y < 0 || head.y >= ceGridRows) {
            mRoundOver = true;
            mAudioSystem.play(*mLoseSfx, mAudioSettings.sfxVolume);
            updateHudText(renderer);
            return;
        }

        bool grew = (head == mFoodCell);
        bool hitSelf = false;
        for (size_t i = 0; i + (grew ? 0u : 1u) < mSnake.size(); ++i) {
            if (mSnake[i] == head) {
                hitSelf = true;
                break;
            }
        }
        if (hitSelf) {
            mRoundOver = true;
            mAudioSystem.play(*mLoseSfx, mAudioSettings.sfxVolume);
            updateHudText(renderer);
            return;
        }

        mSnake.push_front(head);
        if (grew) {
            mScore += 10;
            mAudioSystem.play(*mPickupSfx, mAudioSettings.sfxVolume);
            mParticleBursts.spawn(renderer, mParticlePipeline->getDescriptor(), glm::vec3(cellCenter(head), 0.0f),
                                  mFruitEatEmitterAsset, glm::vec4(ceFruitEatColor, 1.0f));
            if (mSnake.size() <= mSegments.size()) placeFood();
        } else {
            mSnake.pop_back();
        }

        syncSegmentSprites();
        updateHudText(renderer);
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
    SnakeLayer(std::shared_ptr<IFontAsset> fontAsset, uint32_t windowWidth, uint32_t windowHeight,
               ResourceManager& resourceManager, AudioSystem& audioSystem, AudioSettings& audioSettings)
        : mFontAsset(std::move(fontAsset)), mWindowWidth(windowWidth), mWindowHeight(windowHeight),
          mAudioSystem(audioSystem), mAudioSettings(audioSettings),
          mPickupSfx(resourceManager.load<IAudioAsset>("audio/pickup.wav")),
          mLoseSfx(resourceManager.load<IAudioAsset>("audio/lose.wav")),
          mSpriteAtlas(resourceManager.load<ITextureAtlasAsset>("atlases/sprite_atlas.xml")),
          mSpriteMaterialAsset(resourceManager.load<IMaterialAsset>("materials/snake_sprite.xml")),
          mFruitEatEmitterAsset(resourceManager.load<IParticleEmitterAsset>("particle_emitters/fruit_eat.xml")) {}

    void setPaused(bool paused) override {
        mPaused = paused;
    }
    bool isPaused() const override {
        return mPaused;
    }

    /// @brief Consumed by the next onUpdate() (see mRestartRequested's own doc
    ///        comment) - resetRound() needs IRenderer&, which this method
    ///        doesn't receive
    void reset() override {
        mRestartRequested = true;
    }

    void onAttach(IRenderer& renderer) override {
        // Pipeline comes from materials/snake_sprite.xml.
        mPipeline = mSpriteMaterialAsset->instantiate(renderer).pipeline;

        // Hand-built - see BreakoutLayer's identically-reasoned
        // mParticlePipelineDesc doc comment for why a Material can't express
        // this.
        auto particleVertexShader = renderer.loadShader(IShader::Stage::Vertex, AssetId{"shader.particle_vert"});
        auto particleFragmentShader = renderer.loadShader(IShader::Stage::Fragment, AssetId{"shader.particle_frag"});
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
        // whole layer's lifetime.
        mParticleTexture = mFruitEatEmitterAsset->getData()->textureAsset->instantiate(
            *mParticlePipeline, "diffuseTexture", ITexture::Filter::Linear);

        float worldWidth = ceGridCols * ceCellSize;
        float worldHeight = ceGridRows * ceCellSize;
        mOrthoCamera = std::make_shared<VulkanOrthographicCamera>(0.0f, worldWidth, 0.0f, worldHeight, 0.1f, 10.0f);
        mOrthoCamera->lookAt(glm::vec3(0.0f, 0.0f, 1.0f), glm::vec3(0.0f, 0.0f, 0.0f));
        setCamera(mOrthoCamera);

        UVRect whiteUV = mSpriteAtlas->getRegion("white");
        UVRect fruitUV = mSpriteAtlas->getRegion("fruit");

        glm::vec2 segmentSize(ceCellSize * 0.9f, ceCellSize * 0.9f);
        mSegments.reserve(ceMaxSnakeLength);
        for (size_t i = 0; i < ceMaxSnakeLength; ++i) {
            // Head slightly brighter than the body, purely cosmetic.
            glm::vec3 color = (i == 0) ? glm::vec3(0.4f, 1.0f, 0.5f) : glm::vec3(0.25f, 0.75f, 0.35f);
            auto segment =
                std::make_unique<RSprite>(mPipeline, glm::vec2(0.0f), segmentSize, mSpriteAtlas, whiteUV, color);
            segment->onInit(renderer);
            mSegments.push_back(std::move(segment));
        }

        // Uses fruit_1.png art (see atlases/sprite_atlas.xml's "fruit" region)
        // - color stays white so the sprite's own art shows through
        // unmodified.
        mFood = std::make_unique<RSprite>(mPipeline, glm::vec2(0.0f), glm::vec2(ceCellSize * 0.8f), mSpriteAtlas,
                                          fruitUV, glm::vec3(1.0f));
        mFood->onInit(renderer);

        mHud = std::make_unique<ScreenTextLabel>(renderer, *mFontAsset, "Score: 0", glm::vec2(20.0f, 20.0f),
                                                 mWindowWidth, mWindowHeight);

        resetRound(renderer);
    }

    void onDetach() override {}

    void onDestroy(IRenderer& renderer) override {
        for (auto& segment : mSegments) {
            if (segment) segment->onDestroy(renderer);
        }
        if (mFood) mFood->onDestroy(renderer);
        if (mHud) mHud->onDestroy(renderer);
        mParticleBursts.destroyAll(renderer);
    }

    void onRender(IRenderer& renderer) override {
        mPipeline->bind(renderer);
        pushCameraTo(*mPipeline, renderer);
        size_t count = std::min(mSnake.size(), mSegments.size());
        for (size_t i = 0; i < count; ++i) {
            mSegments[i]->onRender(*mPipeline);
        }
        mFood->onRender(*mPipeline);
        mPipeline->unbind(renderer);

        mParticlePipeline->bind(renderer);
        pushCameraTo(*mParticlePipeline, renderer);
        mParticleBursts.render(*mParticlePipeline);
        mParticlePipeline->unbind(renderer);

        mHud->onRender(renderer);
    }

    void onUpdate(float deltaTime, IRenderer& renderer) override {
        if (mPaused) return;
        mParticleBursts.update(deltaTime, renderer, *mParticlePipeline);
        if (mRestartRequested) {
            mRestartRequested = false;
            resetRound(renderer);
            return;
        }
        if (mRoundOver) return;

        mTickAccumulator += deltaTime;
        while (mTickAccumulator >= ceTickInterval) {
            mTickAccumulator -= ceTickInterval;
            step(renderer);
            if (mRoundOver) break;
        }
    }

    bool onKeyboard(const KeyboardEvent& event) override {
        if (event.getAction() != GLFW_PRESS) return false;

        int key = event.getKey();
        if (key == GLFW_KEY_ENTER && mRoundOver) {
            mRestartRequested = true;
            return true;
        }

        switch (key) {
        case GLFW_KEY_LEFT:
            mPendingDirection = glm::ivec2(-1, 0);
            return true;
        case GLFW_KEY_RIGHT:
            mPendingDirection = glm::ivec2(1, 0);
            return true;
        case GLFW_KEY_UP:
            mPendingDirection = glm::ivec2(0, 1);
            return true;
        case GLFW_KEY_DOWN:
            mPendingDirection = glm::ivec2(0, -1);
            return true;
        default:
            return false;
        }
    }
};

} // namespace Aello
