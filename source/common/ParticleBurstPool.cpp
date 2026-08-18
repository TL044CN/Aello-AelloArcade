/**
 * @file ParticleBurstPool.cpp
 * @author Shodan
 * @brief Owns short-lived, one-shot particle "bursts" (a block breaking, a
 *        fruit eaten) on top of the engine's continuous-emission-only
 *        RParticleEmitter
 * @version 0.1
 * @date 2026-08-18
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "common/ParticleBurstPool.hpp"

namespace Aello {

void ParticleBurstPool::spawn(IRenderer& renderer, const ResolvedPipelineDesc& pipelineDesc, const glm::vec3& center,
                              const std::shared_ptr<IParticleEmitterAsset>& emitterAsset, const glm::vec4& colorTint) {
    auto data = emitterAsset->getData();
    auto emitter =
        std::make_unique<RParticleEmitter>(pipelineDesc, center, emitterAsset, ITexture::Filter::Linear, colorTint);
    emitter->onInitSharedTexture(renderer);
    mBursts.push_back(Burst{std::move(emitter), data->lifetimeMax + 0.05f});
}

void ParticleBurstPool::update(float deltaTime, IRenderer& renderer, IPipeline& pipeline) {
    for (auto& burst : mBursts) {
        burst.emitter->onUpdate(deltaTime, pipeline);
        burst.timeRemaining -= deltaTime;
    }
    std::erase_if(mBursts, [&renderer](Burst& burst) {
        if (burst.timeRemaining > 0.0f) {
            return false;
        }
        burst.emitter->onDestroy(renderer);
        return true;
    });
}

void ParticleBurstPool::render(IPipeline& pipeline) {
    for (auto& burst : mBursts) {
        burst.emitter->onRender(pipeline);
    }
}

void ParticleBurstPool::destroyAll(IRenderer& renderer) {
    for (auto& burst : mBursts) {
        burst.emitter->onDestroy(renderer);
    }
    mBursts.clear();
}

} // namespace Aello
