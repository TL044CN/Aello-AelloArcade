/**
 * @file SpriteRenderable.cpp
 * @author Shodan
 * @brief A texture-mapped, tintable, arbitrarily-sized world-space rectangle
 * @version 0.1
 * @date 2026-08-12
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "common/SpriteRenderable.hpp"

#include <Aello/Core/Exceptions.hpp>
#include <Aello/Renderer/IPipeline.hpp>
#include <Aello/Renderer/IRenderer.hpp>

#include <string>

namespace Aello {

namespace {

/// @brief Write (or overwrite) a rectangle's six vertices into an already-sized
///        buffer
/// @param overwrite False for a freshly created buffer (uses createElement()),
///                  true to rewrite an existing one in place (uses
///                  getElement())
void writeCorners(VertexBuffer& buffer, const glm::vec2& center, const glm::vec2& size, const glm::vec3& color,
                  const UVRect& uvRect, float glowIntensity, float renderScale, float rotation, bool overwrite) {
    glm::vec2 half = (size * renderScale) * 0.5f;

    // Calculate corner offsets
    glm::vec2 topLeftOffset(-half.x, half.y);
    glm::vec2 topRightOffset(half.x, half.y);
    glm::vec2 bottomRightOffset(half.x, -half.y);
    glm::vec2 bottomLeftOffset(-half.x, -half.y);

    // Apply rotation if needed
    if (rotation != 0.0f) {
        float cosR = std::cos(rotation);
        float sinR = std::sin(rotation);
        auto rotate = [cosR, sinR](const glm::vec2& v) {
            return glm::vec2(v.x * cosR - v.y * sinR, v.x * sinR + v.y * cosR);
        };
        topLeftOffset = rotate(topLeftOffset);
        topRightOffset = rotate(topRightOffset);
        bottomRightOffset = rotate(bottomRightOffset);
        bottomLeftOffset = rotate(bottomLeftOffset);
    }

    glm::vec3 topLeft(center.x + topLeftOffset.x, center.y + topLeftOffset.y, 0.0f);
    glm::vec3 topRight(center.x + topRightOffset.x, center.y + topRightOffset.y, 0.0f);
    glm::vec3 bottomRight(center.x + bottomRightOffset.x, center.y + bottomRightOffset.y, 0.0f);
    glm::vec3 bottomLeft(center.x + bottomLeftOffset.x, center.y + bottomLeftOffset.y, 0.0f);

    glm::vec3 corners[6] = {topLeft, topRight, bottomRight, topLeft, bottomRight, bottomLeft};
    // Raw [0,1] quad-local corners, independent of uvRect -
    // fragment_shader.hlsl's glow/shape falloff math needs these (not the
    // atlas-mapped `uvs` below, which can be a tiny sub-rectangle of the full UV
    // range for an atlas-packed texture) - see its own comment on why.
    glm::vec2 localUVs[6] = {
        glm::vec2(0.0f, 0.0f), glm::vec2(1.0f, 0.0f), glm::vec2(1.0f, 1.0f),
        glm::vec2(0.0f, 0.0f), glm::vec2(1.0f, 1.0f), glm::vec2(0.0f, 1.0f),
    };
    glm::vec2 uvs[6] = {
        uvRect.apply(glm::vec2(0.0f, 0.0f)), uvRect.apply(glm::vec2(1.0f, 0.0f)), uvRect.apply(glm::vec2(1.0f, 1.0f)),
        uvRect.apply(glm::vec2(0.0f, 0.0f)), uvRect.apply(glm::vec2(1.0f, 1.0f)), uvRect.apply(glm::vec2(0.0f, 1.0f)),
    };

    for (uint32_t i = 0; i < 6; ++i) {
        auto element = overwrite ? buffer.getElement(i) : buffer.createElement();
        element.setName("input.position", corners[i]);
        element.setName("input.color", color);
        element.setName("input.uv", uvs[i]);
        element.setName("input.glowIntensity", glowIntensity);
        element.setName("input.localUV", localUVs[i]);
    }
}

} // namespace

void RSprite::onInit(IRenderer& renderer) {
    // mPipeline is already the exact, caller-resolved instance to build
    // against - see this class's own doc comment on why this must NOT be
    // re-derived via renderer.getPipeline(desc) here.
    mVertexBuffer = mPipeline->createVertexBuffer(6, BufferUsage::Dynamic);
    if (not mVertexBuffer) {
        throw Exceptions::PipelineException("Failed to create vertex buffer");
    }

    writeCorners(*mVertexBuffer, mCenter, mSize, mColor, mUVRect, mGlowIntensity, mRenderScale, mRotation, false);
    mPipeline->uploadVertexBuffer(mVertexBuffer);

    mTexture = mAtlasAsset->instantiate(*mPipeline, "diffuseTexture", mFilter);
}

void RSprite::onRender(IPipeline& pipeline) {
    if (mTexture and not mTexture->isReady()) {
        return; // not yet safe to sample - see ITexture::isReady()
    }
    pipeline.draw(mVertexBuffer);
}

void RSprite::onDestroy(IRenderer& /*renderer*/) {
    if (not mVertexBuffer) return;
    mPipeline->destroyVertexBuffer(mVertexBuffer);
}

void RSprite::setCenter(IPipeline& pipeline, const glm::vec2& center) {
    mCenter = center;
    writeCorners(*mVertexBuffer, mCenter, mSize, mColor, mUVRect, mGlowIntensity, mRenderScale, mRotation, true);
    pipeline.updateVertexBuffer(mVertexBuffer);
}

void RSprite::setColor(IPipeline& pipeline, const glm::vec3& color) {
    mColor = color;
    writeCorners(*mVertexBuffer, mCenter, mSize, mColor, mUVRect, mGlowIntensity, mRenderScale, mRotation, true);
    pipeline.updateVertexBuffer(mVertexBuffer);
}

void RSprite::setGlowIntensity(IPipeline& pipeline, float intensity) {
    mGlowIntensity = intensity;
    writeCorners(*mVertexBuffer, mCenter, mSize, mColor, mUVRect, mGlowIntensity, mRenderScale, mRotation, true);
    pipeline.updateVertexBuffer(mVertexBuffer);
}

void RSprite::setRenderScale(IPipeline& pipeline, float scale) {
    mRenderScale = scale;
    writeCorners(*mVertexBuffer, mCenter, mSize, mColor, mUVRect, mGlowIntensity, mRenderScale, mRotation, true);
    pipeline.updateVertexBuffer(mVertexBuffer);
}

void RSprite::setRotation(IPipeline& pipeline, float radians) {
    mRotation = radians;
    writeCorners(*mVertexBuffer, mCenter, mSize, mColor, mUVRect, mGlowIntensity, mRenderScale, mRotation, true);
    pipeline.updateVertexBuffer(mVertexBuffer);
}

void RSprite::setFrame(IPipeline& pipeline, const UVRect& region) {
    mAnimationFrames.clear(); // cancel any in-progress animation
    mUVRect = region;
    writeCorners(*mVertexBuffer, mCenter, mSize, mColor, mUVRect, mGlowIntensity, mRenderScale, mRotation, true);
    pipeline.updateVertexBuffer(mVertexBuffer);
}

void RSprite::playAnimation(IPipeline& pipeline, std::vector<UVRect> frames, float frameDurationSeconds, bool loop) {
    mAnimationFrames = std::move(frames);
    mFrameDuration = frameDurationSeconds;
    mLoop = loop;
    mFrameIndex = 0;
    mFrameTimer = 0.0f;
    // Unlike RAnimatedSprite::playAnimation(), the first frame shows
    // immediately rather than waiting for onUpdate() to first cross
    // frameDurationSeconds - see this method's own doc comment.
    mUVRect = mAnimationFrames[mFrameIndex];
    writeCorners(*mVertexBuffer, mCenter, mSize, mColor, mUVRect, mGlowIntensity, mRenderScale, mRotation, true);
    pipeline.updateVertexBuffer(mVertexBuffer);
}

void RSprite::onUpdate(float deltaTime, IPipeline& pipeline) {
    if (mAnimationFrames.empty()) return; // no animation playing

    mFrameTimer += deltaTime;
    bool advanced = false;
    UVRect finalFrame = mUVRect;
    while (mFrameTimer >= mFrameDuration) {
        mFrameTimer -= mFrameDuration;
        ++mFrameIndex;
        advanced = true;
        if (mFrameIndex >= mAnimationFrames.size()) {
            if (mLoop) {
                mFrameIndex = 0;
            } else {
                mFrameIndex = static_cast<uint32_t>(mAnimationFrames.size()) - 1;
                // Captured before clear() - RAnimatedSprite::onUpdate() (the
                // reference this mirrors) indexes mAnimationFrames[mFrameIndex]
                // AFTER clearing it in this same branch, reading out of an
                // already-emptied vector.
                finalFrame = mAnimationFrames[mFrameIndex];
                mAnimationFrames.clear(); // sequence finished - stops future advancement
                break;
            }
        }
    }

    if (advanced) {
        mUVRect = mAnimationFrames.empty() ? finalFrame : mAnimationFrames[mFrameIndex];
        writeCorners(*mVertexBuffer, mCenter, mSize, mColor, mUVRect, mGlowIntensity, mRenderScale, mRotation, true);
        pipeline.updateVertexBuffer(mVertexBuffer);
    }
}

} // namespace Aello
