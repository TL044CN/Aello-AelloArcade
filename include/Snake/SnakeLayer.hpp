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
#include <Aello/Renderer/Scene/BurstPool.hpp>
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

#include <Aello/Renderer/Scene/DrawCommand.hpp>

namespace Aello {

/// @brief Snake game mode.
class SnakeLayer : public IPausableLayer {
private:
    static constexpr int ceGridCols = 20;
    static constexpr int ceGridRows = 15;
    static constexpr float ceCellSize = 1.0f;
    static constexpr float ceTickInterval = 0.15f;
    static constexpr size_t ceMaxSnakeLength = 64;
    static constexpr glm::vec3 ceFruitEatColor{1.0f, 0.95f, 0.5f};

    std::shared_ptr<IFontAsset> mFontAsset;
    uint32_t mWindowWidth;
    uint32_t mWindowHeight;

    AudioSystem& mAudioSystem;
    AudioSettings& mAudioSettings;
    std::shared_ptr<IAudioAsset> mPickupSfx;
    std::shared_ptr<IAudioAsset> mLoseSfx;

    std::shared_ptr<ITextureAtlasAsset> mSpriteAtlas;

    std::shared_ptr<IMaterialAsset> mSpriteMaterialAsset;

    std::shared_ptr<IParticleEmitterAsset> mFruitEatEmitterAsset;

    std::shared_ptr<IPipeline> mPipeline;

    PipelineDesc mParticlePipelineDesc;
    std::shared_ptr<IPipeline> mParticlePipeline;
    std::unique_ptr<ITexture> mParticleTexture;
    BurstPool mParticleBursts;

    std::shared_ptr<VulkanOrthographicCamera> mOrthoCamera;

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
    /// @brief Construct the layer.
    /// @param fontAsset Font for the HUD label.
    /// @param windowWidth Main window width in pixels.
    /// @param windowHeight Main window height in pixels.
    /// @param resourceManager Resource manager for asset loading.
    /// @param audioSystem Audio system.
    /// @param audioSettings Audio settings.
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

    void reset() override {
        mRestartRequested = true;
    }

    void onAttach(IRenderer& renderer) override {
        mPipeline = mSpriteMaterialAsset->instantiate(renderer).pipeline;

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
            glm::vec3 color = (i == 0) ? glm::vec3(0.4f, 1.0f, 0.5f) : glm::vec3(0.25f, 0.75f, 0.35f);
            auto segment =
                std::make_unique<RSprite>(mPipeline, glm::vec2(0.0f), segmentSize, mSpriteAtlas, whiteUV, color);
            segment->onInit(renderer);
            mSegments.push_back(std::move(segment));
        }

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
            Aello::submitDrawCommands(*mPipeline, *mSegments[i]);
        }
        Aello::submitDrawCommands(*mPipeline, *mFood);
        mPipeline->unbind(renderer);

        mParticlePipeline->bind(renderer);
        pushCameraTo(*mParticlePipeline, renderer);
        std::vector<DrawCommand> burstCommands;
        mParticleBursts.collectDrawCommands(burstCommands);
        for (const DrawCommand& command : burstCommands) {
            Aello::submitDrawCommand(*mParticlePipeline, command);
        }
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
