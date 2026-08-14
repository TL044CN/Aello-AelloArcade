/**
 * @file SpriteRenderable.hpp
 * @author Shodan
 * @brief A texture-mapped, tintable, arbitrarily-sized world-space rectangle
 * @version 0.1
 * @date 2026-08-12
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include <Aello/Renderer/IRenderable.hpp>
#include <Aello/Renderer/ITexture.hpp>
#include <Aello/Renderer/PipelineDesc.hpp>
#include <Aello/Renderer/UVRect.hpp>
#include <Aello/Renderer/VertexBuffer.hpp>
#include <Aello/Resource/ITextureAtlasAsset.hpp>

#include <glm/glm.hpp>

#include <memory>
#include <vector>

namespace Aello {

/// @brief A texture-mapped, tintable, axis-aligned world-space rectangle of
/// arbitrary width/height
/// @details Modeled directly on Aello::RQuad (AelloEngine/Renderer/Renderables/
///          QuadRenderable.hpp), which bakes a fixed 1x1 unit quad with no
///          scale parameter - too inflexible for game objects that aren't
///          square (a paddle, a snake segment, a tile). Kept local to this
///          project rather than extending the engine, since it's purely a
///          demo/game-specific convenience. Uses BufferUsage::Dynamic (not
///          RQuad's Static) since most game objects built from this class move
///          or recolor every frame/tick (ball, snake segments, player) -
///          setCenter()/setColor() rewrite the existing buffer's six vertices
///          in place and re-upload, rather than destroying and rebuilding.
///
///          Always textured, tinted by `color` (default white = no tint) - a
///          flat-colored object (Breakout's paddle/ball/bricks) just samples
///          a "white" region out of the shared atlas, so `color` alone still
///          fully determines the visible result. Always draws a region of a
///          packed ITextureAtlasAsset, not a standalone texture - every
///          texture in this app (including that flat white pixel) is a
///          member of one shared atlas (see atlases/sprite_atlas.xml), so
///          there is no remaining use case for a plain non-atlas texture
///          source here.
///
///          Takes an already-created std::shared_ptr<IPipeline> directly,
///          NOT a PipelineDesc - deliberately. Aello::IRenderer's pipeline
///          cache is keyed purely by PipelineDesc::hash(), and every RSprite
///          in a scene sharing one shader pair would therefore hash
///          identically even if each one bound a DIFFERENT texture -
///          IPipeline::createTexture() binds into a single descriptor set
///          owned by the pipeline object itself, so re-deriving "the"
///          pipeline via a hash lookup in onInit()/onDestroy() would
///          silently return whichever OTHER sprite's pipeline instance was
///          cached there last, clobbering its texture binding (this
///          happened - see RpgLayer's history). Now that every RSprite in
///          the app samples the SAME shared atlas texture (just different
///          regions of it), this is no longer a real risk in practice - but
///          the contract stays the same regardless: the caller (the owning
///          layer, normally via IMaterialAsset::instantiate()) resolves the
///          pipeline once and hands every RSprite construction that same
///          instance.
class RSprite : public IRenderable {
private:
    std::unique_ptr<VertexBuffer> mVertexBuffer;
    std::unique_ptr<ITexture> mTexture;
    std::shared_ptr<IPipeline> mPipeline;
    std::shared_ptr<ITextureAtlasAsset> mAtlasAsset;
    ITexture::Filter mFilter;
    glm::vec2 mCenter;
    glm::vec2 mSize;
    glm::vec3 mColor;
    UVRect mUVRect;
    float mGlowIntensity = 0.0f;
    float mRenderScale = 1.0f;
    float mRotation = 0.0f; // Rotation in radians

    /// @brief Animation state - inactive (mAnimationFrames empty) until
    ///        playAnimation() is called, mirrors
    ///        Aello::RAnimatedSprite's own fields/onUpdate() loop
    ///        (AelloEngine/Renderer/Renderables/AnimatedSpriteRenderable.hpp)
    ///        - kept local here rather than reusing that engine class since
    ///        it's built against a different, incompatible vertex format/
    ///        shader pair (position+uv only, no color/glow/localUV) than
    ///        every RSprite in this app shares. mUVRect above doubles as
    ///        "the currently displayed frame" - no separate current-frame
    ///        field - so setColor()/setGlowIntensity()/setRotation() keep
    ///        working unchanged while an animation plays.
    std::vector<UVRect> mAnimationFrames;
    float mFrameDuration = 0.0f;
    bool mLoop = true;
    uint32_t mFrameIndex = 0;
    float mFrameTimer = 0.0f;

public:
    /// @brief Construct a new RSprite drawing one named region of a packed
    ///        texture atlas
    /// @param pipeline The pipeline to build against - see this class's own
    ///                 doc comment on why this is an already-resolved
    ///                 pipeline, not a PipelineDesc
    /// @param center World-space center of the rectangle
    /// @param size World-space width/height of the rectangle
    /// @param atlasAsset The packed atlas to sample from - use its "white"
    ///                   region for a flat-tinted (untextured-looking) sprite
    /// @param uvRect The atlas region to draw - see
    /// ITextureAtlasAsset::getRegion()
    /// @param color Tint multiplied over the sampled region - the solid color
    ///              to draw with when uvRect selects a solid-white region
    /// @param filter Sampling mode for the texture - Nearest (default) for
    ///               pixel-art sprites/tiles, Linear for photographic textures
    explicit RSprite(std::shared_ptr<IPipeline> pipeline, const glm::vec2& center, const glm::vec2& size,
                     std::shared_ptr<ITextureAtlasAsset> atlasAsset, const UVRect& uvRect,
                     const glm::vec3& color = glm::vec3(1.0f), ITexture::Filter filter = ITexture::Filter::Nearest)
        : mPipeline(std::move(pipeline)), mAtlasAsset(std::move(atlasAsset)), mFilter(filter), mCenter(center),
          mSize(size), mColor(color), mUVRect(uvRect) {}

    void onInit(IRenderer& renderer) override;
    void onRender(IPipeline& pipeline) override;
    void onDestroy(IRenderer& renderer) override;

    /// @brief Advance the current animation (a no-op if playAnimation() was
    ///        never called) and rewrite this sprite's UV in place - mirrors
    ///        Aello::RAnimatedSprite::onUpdate()'s own catch-up loop
    /// @param deltaTime Seconds elapsed since the last update
    /// @param pipeline The pipeline this sprite was built against (see onInit())
    void onUpdate(float deltaTime, IPipeline& pipeline) override;

    /// @brief Get the rectangle's current world-space center
    const glm::vec2& getCenter() const {
        return mCenter;
    }

    /// @brief Get the rectangle's world-space width/height
    const glm::vec2& getSize() const {
        return mSize;
    }

    /// @brief Get the rectangle's current tint color
    const glm::vec3& getColor() const {
        return mColor;
    }

    /// @brief Move this sprite to a new world-space center and re-upload its
    ///        vertex data
    /// @param pipeline The pipeline this sprite was built against (see onInit())
    /// @param center The new world-space center
    void setCenter(IPipeline& pipeline, const glm::vec2& center);

    /// @brief Retint this sprite and re-upload its vertex data
    /// @param pipeline The pipeline this sprite was built against (see onInit())
    /// @param color The new tint color
    void setColor(IPipeline& pipeline, const glm::vec3& color);

    /// @brief Set the glow intensity for shader-based edge glow effect
    /// @param pipeline The pipeline this sprite was built against (see onInit())
    /// @param intensity Glow intensity (0.0 = no glow, 1.0+ = strong glow)
    void setGlowIntensity(IPipeline& pipeline, float intensity);

    /// @brief Set the render scale (rendering size vs collision size)
    /// @param pipeline The pipeline this sprite was built against (see onInit())
    /// @param scale Scale multiplier for rendering (>1.0 for glow extension)
    void setRenderScale(IPipeline& pipeline, float scale);

    /// @brief Set the rotation angle
    /// @param pipeline The pipeline this sprite was built against (see onInit())
    /// @param radians Rotation angle in radians
    void setRotation(IPipeline& pipeline, float radians);

    /// @brief Switch to a single static atlas region, cancelling any
    ///        in-progress animation, and re-upload immediately
    /// @param pipeline The pipeline this sprite was built against (see onInit())
    /// @param region The UV sub-rectangle to show
    void setFrame(IPipeline& pipeline, const UVRect& region);

    /// @brief Begin advancing through an explicit, ordered list of atlas
    ///        frames - e.g. an Aello::AtlasAnimation's already-resolved
    ///        `frames` (see ITextureAtlasAsset::getAnimation())
    /// @details Unlike Aello::RAnimatedSprite's own playAnimation(), the first
    ///          frame is shown immediately (re-uploaded before this call
    ///          returns) rather than only once onUpdate() first crosses
    ///          frameDurationSeconds - a directional sprite switching
    ///          animations on a keypress should read as facing the new
    ///          direction instantly, not one frame late.
    /// @param frames The frame sequence, in playback order - must be non-empty
    /// @param frameDurationSeconds How long each frame is shown before advancing
    /// @param loop True: wraps back to the first frame after the last. False:
    ///             holds on the last frame once reached.
    void playAnimation(IPipeline& pipeline, std::vector<UVRect> frames, float frameDurationSeconds, bool loop = true);
};

} // namespace Aello
