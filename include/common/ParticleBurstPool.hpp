/**
 * @file ParticleBurstPool.hpp
 * @author Shodan
 * @brief Owns short-lived, one-shot particle "bursts" (a block breaking, a
 *        fruit eaten) on top of the engine's continuous-emission-only
 *        RParticleEmitter
 * @version 0.1
 * @date 2026-08-14
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include <Aello/Renderer/IPipeline.hpp>
#include <Aello/Renderer/IRenderer.hpp>
#include <Aello/Renderer/PipelineDesc.hpp>
#include <Aello/Renderer/Renderables/ParticleEmitterRenderable.hpp>
#include <Aello/Resource/IParticleEmitterAsset.hpp>

#include <glm/glm.hpp>

#include <algorithm>
#include <memory>
#include <vector>

namespace Aello {

/// @brief Owns zero or more short-lived RParticleEmitters, each started by
///        spawn() and automatically destroyed once every particle it could
///        ever hold has finished its lifetime
/// @details A burst is faked by pairing RParticleEmitter with an emitter
///          asset whose EmissionRate is high relative to its MaxParticles (so
///          effectively every particle spawns within the first onUpdate()
///          tick after spawn()), and destroying the RParticleEmitter once
///          getData()->lifetimeMax has elapsed.
///
///          Every burst is initialized via
///          RParticleEmitter::onInitSharedTexture() rather than onInit():
///          many independently-destroyed bursts sharing one pipeline each
///          owning their own texture in that pipeline's ONE descriptor slot
///          corrupts every other user of the pipeline the moment any one is
///          torn down. The caller MUST have already bound a texture into
///          that pipeline itself (once, up front, e.g. via
///          ITextureAsset::instantiate()) and keep it alive for as long as
///          the pipeline is used.
class ParticleBurstPool {
private:
    struct Burst {
        std::unique_ptr<RParticleEmitter> emitter;
        float timeRemaining;
    };

    std::vector<Burst> mBursts;

public:
    /// @brief Start one new burst at `center`, using `emitterAsset`'s current
    /// data
    /// @param renderer Used to initialize the new burst's GPU resources
    /// immediately
    /// @param pipelineDesc Must match whatever pipeline update()/render() are
    /// later
    ///                     called with, AND must already have a texture bound
    ///                     into its "diffuseTexture" slot by the caller - see
    ///                     this class's own doc comment
    /// @param center World-space point every particle in this burst spawns
    /// relative to
    /// @param emitterAsset The burst's tunable behavior - its lifetimeMax (at
    ///                     the moment of this call) determines how long this
    ///                     burst stays alive before being torn down; a +0.05s
    ///                     buffer is added against frame-timing slop, so the
    ///                     last particle's fade is never cut off a frame early.
    ///                     Its own texture is never used (see
    ///                     onInitSharedTexture()) - the caller's
    ///                     externally-bound texture is what actually draws.
    /// @param colorTint Multiplied over the asset's own colorStart/colorEnd
    ///                  gradient (default white = no-op) - see
    ///                  RParticleEmitter's own constructor doc comment. Lets
    ///                  ONE shared, neutral-colored emitter asset (e.g. one
    ///                  "brick_break.xml") be recolored per burst instead of
    ///                  needing a near-duplicate asset file per color variant.
    void spawn(IRenderer& renderer, const ResolvedPipelineDesc& pipelineDesc, const glm::vec3& center,
               const std::shared_ptr<IParticleEmitterAsset>& emitterAsset,
               const glm::vec4& colorTint = glm::vec4(1.0f));

    /// @brief Advance every active burst, destroying+removing any that have
    /// finished
    void update(float deltaTime, IRenderer& renderer, IPipeline& pipeline);

    /// @brief Draw every active burst's particles via the bound pipeline
    void render(IPipeline& pipeline);

    /// @brief Immediately destroy every active burst - call from the owning
    /// layer's
    ///        onDestroy()
    void destroyAll(IRenderer& renderer);
};

} // namespace Aello
