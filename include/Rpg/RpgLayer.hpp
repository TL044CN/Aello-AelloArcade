/**
 * @file RpgLayer.hpp
 * @author Shodan
 * @brief A small, self-contained top-down "RPG-like" walk-around demo
 * @version 0.1
 * @date 2026-08-12
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include "Components.hpp"
#include "common/AudioSettings.hpp"
#include "common/Collision.hpp"
#include "common/IPausableLayer.hpp"
#include "common/ShadowCasterBox.hpp"
#include <Aello/Renderer/Renderables/SpriteRenderable.hpp>

#include <Aello/Camera/OrthographicCamera.hpp>
#include <Aello/Core/AudioSystem.hpp>
#include <Aello/Core/Exceptions.hpp>
#include <Aello/Event/KeyboardEvent.hpp>
#include <Aello/Renderer/IRenderTarget.hpp>
#include <Aello/Renderer/IRenderer.hpp>
#include <Aello/Renderer/IShader.hpp>
#include <Aello/Renderer/Light.hpp>
#include <Aello/Renderer/PipelineDesc.hpp>
#include <Aello/Renderer/Renderables/ScreenTextLabel.hpp>
#include <Aello/Resource/IAudioAsset.hpp>
#include <Aello/Resource/IFontAsset.hpp>
#include <Aello/Resource/IMaterialAsset.hpp>
#include <Aello/Resource/ITextureAtlasAsset.hpp>
#include <Aello/Resource/ResourceManager.hpp>

#include <Aello_GUI/Core/IWidget.hpp>

#include <Aello_Physics/ECS/Registry.hpp>

#include <GLFW/glfw3.h>
#include <glm/glm.hpp>

#include <array>
#include <cmath>
#include <format>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace Aello {

/// @brief A small top-down tile map: the player (a Soldier sprite) moves
///        freely, blocked by obstacle tiles and NPCs' AABBs; standing near
///        an NPC and pressing E opens the Merchant's shop, cycles the Orc's
///        Hurt/Death preview, or shows a generic message for the Guard
/// @details Player position is continuous (mPlayerPosition), resolved every
///          onUpdate() against obstacle/border/NPC AABBs one axis at a time
///          (see collidesAt()) so the player slides along walls. NPCs stay
///          grid-cell-locked via GridPosition. No real combat/inventory -
///          Attack/Hurt/Death animations are wired and previewable, not
///          backed by HP/damage. Soldier/Orc art only faces right, so
///          left-facing movement uses RSprite::setFlipX() rather than
///          mirrored art; purely-vertical movement keeps the last facing.
class RpgLayer : public IPausableLayer {
private:
    static constexpr int ceGridCols = 16;
    static constexpr int ceGridRows = 12;
    static constexpr float ceCellSize = 1.0f;
    static constexpr glm::ivec2 cePlayerStartCell{3, 3};

    /// @brief The camera's visible window, in cells - smaller than
    ///        ceGridCols/ceGridRows on purpose so the map no longer fits on
    ///        screen all at once and updateCamera() actually has something to
    ///        scroll; previously the camera's ortho bounds were set to the
    ///        full world size, so every cell was always visible and nothing
    ///        ever moved.
    static constexpr int ceViewportCols = 10;
    static constexpr int ceViewportRows = 8;

    /// @brief World-space height (Z, "up" toward the camera - see
    ///        mOrthoCamera's own lookAt() call below) every point light sits
    ///        at - real shadow casting needs a light genuinely above the
    ///        ground/casters, not level with them (Z=0, where lights sat
    ///        before this feature existed, is geometrically degenerate for
    ///        casting a shadow). Deliberately well above every shadow-caster
    ///        box's tallest point (ceActorCasterHeight/ceCrateCasterHeight), not
    ///        just barely - a light only modestly higher than the floor it's
    ///        illuminating (originally 1.2) sends most of its rays out at a
    ///        near-grazing angle, i.e. very close to the cube shadow map's own
    ///        face-boundary directions, which is exactly where a cubemap can
    ///        sample the WRONG face's stored distance - visible as a sharp,
    ///        straight-edged light/dark polygon slicing across the floor
    ///        (confirmed by the user's own screenshot). A steeper angle keeps
    ///        most illuminated ground well inside a face's interior instead.
    static constexpr float ceLightHeight = 3.0f * ceCellSize;

    /// @brief Footprint/height of the player's and each NPC's invisible
    ///        shadow-caster box (see RShadowCasterBox) - independent of their
    ///        visible RSprite's own size, which stays exactly as before.
    static constexpr glm::vec2 ceActorCasterFootprint{0.5f * ceCellSize, 0.5f * ceCellSize};
    static constexpr float ceActorCasterHeight = 0.8f * ceCellSize;
    /// @brief Footprint/height of each crate obstacle's shadow-caster box
    static constexpr glm::vec2 ceCrateCasterFootprint{0.75f * ceCellSize, 0.75f * ceCellSize};
    static constexpr float ceCrateCasterHeight = 0.6f * ceCellSize;

    static constexpr float ceCePlayerSpeed = 3.0f * ceCellSize; ///< World units/second
    /// @brief Full width/height, smaller than the visible sprite so the
    ///        player can slip through a single-cell-wide gap
    static constexpr glm::vec2 ceCollisionSize{0.6f * ceCellSize, 0.6f * ceCellSize};
    static constexpr float ceInteractRadius = 1.1f * ceCellSize; ///< See adjacentEntity()

    enum class PlayerAnimState { Idle, Walk, Attack };
    /// @brief Cycled by E-interact - see onKeyboard(). Preview only, no real HP/combat.
    enum class EnemyDemoState { Idle, Hurt, Death };

    std::shared_ptr<IFontAsset> mFontAsset;
    uint32_t mWindowWidth;
    uint32_t mWindowHeight;

    AudioSystem& mAudioSystem;
    AudioSettings& mAudioSettings;
    std::shared_ptr<IAudioAsset> mStepSfx;

    /// @brief Declarative shader/pipeline-state/texture source for
    ///        mSpritePipeline below - see materials/sprite_lit.xml. Used for
    ///        the player/NPC/obstacle sprites - no normal-map art exists for
    ///        those, so this stays ambient+point-light+shadow only. Floor/wall
    ///        tiles use mFloorMaterialAsset instead (below), which adds
    ///        normal-mapping on top.
    std::shared_ptr<IMaterialAsset> mSpriteMaterialAsset;
    /// @brief materials/floor_lit.xml - floor/wall tiles' own material (own
    ///        pipeline/descriptor set, own atlases - see mFloorAtlas/
    ///        mFloorNormalAtlas's own doc comments for why floor/wall can't
    ///        just extend mSpriteMaterialAsset)
    std::shared_ptr<IMaterialAsset> mFloorMaterialAsset;

    /// @brief The one shared atlas backing every player/NPC/obstacle sprite in
    ///        this layer - held onto (not just passed through onAttach())
    ///        since every RSprite constructed in onAttach() needs it, to fetch
    ///        its own region's UVRect via getRegion()
    std::shared_ptr<ITextureAtlasAsset> mSpriteAtlas;
    /// @brief Floor/wall tiles' own diffuse atlas - a single-image, cobble-only
    ///        atlas (atlases/floor_atlas.xml), deliberately separate from
    ///        mSpriteAtlas (which packs 6 different source images together) -
    ///        see mFloorNormalAtlas's own doc comment for why.
    std::shared_ptr<ITextureAtlasAsset> mFloorAtlas;
    /// @brief Floor/wall tiles' normal-map atlas (atlases/floor_atlas_normal.xml,
    ///        a copy of AelloTest/textures/cobble_tileset_normal.png - the
    ///        exact same cobble tileset's normal map). Independently packed
    ///        from mFloorAtlas on purpose: ITextureAtlasAsset::instantiate()
    ///        uploads a whole packed atlas canvas regardless of which region
    ///        was asked for, so a NormalMap binding needs its own atlas asset -
    ///        and that's only guaranteed to place identically to mFloorAtlas's
    ///        own packing if both are single-image atlases (see
    ///        AelloTest/include/LitObjectLayer.hpp's own normalAtlas doc
    ///        comment on this exact constraint) - verified live in onAttach()
    ///        via an assertSameRegion() check, not just assumed.
    std::shared_ptr<ITextureAtlasAsset> mFloorNormalAtlas;

    std::vector<Item> mMerchantItems;
    GUI::IWidget* mShopWindowRoot;

    std::shared_ptr<OrthographicCamera> mOrthoCamera;

    /// @brief Own the FULL MaterialInstance IMaterialAsset::instantiate()
    ///        returns - not just its .pipeline - since MaterialInstance itself
    ///        owns the actual texture objects (`.textures`, a
    ///        vector<unique_ptr<ITexture>>) bound into the pipeline's
    ///        descriptor set. Discarding everything but .pipeline (as this
    ///        code used to) let the temporary MaterialInstance's textures be
    ///        destroyed at the end of that statement, leaving the descriptor
    ///        set pointing at dangling VkImageView/VkSampler handles - the
    ///        real cause of a "NormalMap ... invalid or has been destroyed"
    ///        validation error (diffuseTexture happened to still look right by
    ///        sheer luck of what got reused, NormalMap didn't). Matches
    ///        AelloTest::LitObjectLayer's own `MaterialInstance mMaterial;`
    ///        member pattern.
    MaterialInstance mSpriteMaterial;
    MaterialInstance mFloorMaterial;
    std::shared_ptr<IPipeline> mSpritePipeline;
    std::shared_ptr<IPipeline> mFloorPipeline;

    /// @brief One offscreen cubemap render target + matching depth/distance
    ///        shadow-cast pipeline per point-light slot (Aello::kMaxPointLights,
    ///        4) - always all 4 built in onAttach() regardless of how many
    ///        lights are actually configured below (only 3 real lights exist),
    ///        matching AelloTest::LitObjectLayer's own "always bind every
    ///        declared slot" convention (sprite_lit_frag.hlsl/floor_lit_frag.hlsl
    ///        unconditionally declare PointShadowMap0..3, so every pipeline
    ///        sampling them needs all 4 bound regardless).
    std::array<std::shared_ptr<IRenderTarget>, ceMaxPointLights> mPointShadowMaps;
    std::array<std::shared_ptr<IPipeline>, ceMaxPointLights> mPointShadowCastPipelines;

    std::vector<std::unique_ptr<RSprite>> mFloorSprites;
    std::vector<std::unique_ptr<RSprite>> mBorderWalls;

    /// @brief A single obstacle cell - an empty `chasmRegion` draws the plain
    ///        crate sprite, a non-empty one names the atlas region (one piece
    ///        of the tileset's own 3x3 pit motif, see atlases/sprite_atlas.xml)
    ///        drawn there instead; both block movement identically (see
    ///        isObstacle())
    struct ObstacleCell {
        glm::ivec2 cell;
        std::string_view chasmRegion;
    };
    std::vector<ObstacleCell> mObstacleCells;
    std::vector<std::unique_ptr<RSprite>> mObstacleSprites;
    /// @brief One shadow-caster box per plain crate obstacle only (not the
    ///        chasm/pit tiles - a hole in the ground casts nothing) - built
    ///        once in onAttach() and never repositioned (crates are static)
    std::vector<std::unique_ptr<RShadowCasterBox>> mObstacleShadowCasters;

    /// @brief Owns every Player/Guard/Merchant entity and their GridPosition/
    ///        Actor/SpriteRef/Merchant components - see this class's own doc
    ///        comment on why this is a bare Registry, not a PhysicsWorld
    Aello::Physics::Registry mRegistry;
    Aello::Physics::Entity mPlayerEntity;
    std::unique_ptr<RSprite> mPlayerSprite;
    /// @brief Repositioned every onUpdate() as the player moves - the only
    ///        shadow-caster box that ever needs to move
    std::unique_ptr<RShadowCasterBox> mPlayerShadowCaster;

    /// @brief Canonical continuous position - unlike every NPC, not a
    ///        GridPosition, since the player isn't cell-locked
    glm::vec2 mPlayerPosition{0.0f};
    /// @brief Set by onKeyboard() on press/release, matching
    ///        Breakout::Paddle's mMovingLeft/mMovingRight pattern
    bool mMoveLeftHeld = false;
    bool mMoveRightHeld = false;
    bool mMoveUpHeld = false;
    bool mMoveDownHeld = false;
    bool mFacingLeft = false;        ///< Purely-vertical movement leaves this unchanged
    float mStepDistanceAccum = 0.0f; ///< Distance since the last footstep sound

    AtlasAnimation mIdleAnim;
    AtlasAnimation mWalkAnim;
    std::array<AtlasAnimation, 3> mAttackAnims; ///< Cycled round-robin on each Space press
    size_t mAttackCycleIndex = 0;
    PlayerAnimState mPlayerAnimState = PlayerAnimState::Idle;
    float mAttackElapsed = 0.0f; ///< Vs. mAttackDuration, gates the return to Idle/Walk
    float mAttackDuration = 0.0f;

    /// @brief Guard and Merchant, index-aligned with mNpcSprites - the actual
    ///        renderable storage/ownership lives here (and in mPlayerSprite
    ///        above), not in the registry's SpriteRef components, since
    ///        ComponentPool has no destroy/teardown hook to call
    ///        onDestroy(renderer) through - see SpriteRef's own doc comment
    std::vector<Aello::Physics::Entity> mNpcEntities;
    std::vector<std::unique_ptr<RSprite>> mNpcSprites;
    /// @brief Shadow-caster boxes, index-aligned with mNpcSprites/
    ///        mNpcEntities - built once in onAttach() and never repositioned
    ///        (NPCs never move in this game)
    std::vector<std::unique_ptr<RShadowCasterBox>> mNpcShadowCasters;

    /// @brief Tracked separately so E-interact can drive its animation cycle
    ///        instead of the generic "I have nothing for you" message
    Aello::Physics::Entity mOrcEntity;
    size_t mOrcSpriteIndex = 0; ///< Index into mNpcSprites/mNpcEntities
    AtlasAnimation mOrcIdleAnim;
    AtlasAnimation mOrcHurtAnim;
    AtlasAnimation mOrcDeathAnim;
    EnemyDemoState mOrcState = EnemyDemoState::Idle;

    /// @brief The NPC entity the player is currently adjacent to, refreshed
    ///        every onUpdate() - a null Entity when nothing is adjacent
    Aello::Physics::Entity mAdjacentEntity;
    /// @brief Set by onKeyboard() when E is pressed adjacent to a non-Merchant
    ///        NPC, shown by onUpdate() in place of the default "You are near"
    ///        text until the player moves away
    std::string mInteractionMessage;

    std::unique_ptr<ScreenTextLabel> mHud;

    bool mPaused = false;

    glm::vec2 cellCenter(const glm::ivec2& cell) const {
        return glm::vec2((static_cast<float>(cell.x) + 0.5f) * ceCellSize,
                         (static_cast<float>(cell.y) + 0.5f) * ceCellSize);
    }

    bool isBorder(const glm::ivec2& cell) const {
        return cell.x <= 0 || cell.x >= ceGridCols - 1 || cell.y <= 0 || cell.y >= ceGridRows - 1;
    }

    bool isObstacle(const glm::ivec2& cell) const {
        if (isBorder(cell)) return true;
        for (const auto& obstacle : mObstacleCells) {
            if (obstacle.cell == cell) return true;
        }
        return false;
    }

    /// @brief The atlas region id for a border cell's wall tile - one of the
    ///        tileset's own 8 directional/corner wall tiles (see
    ///        atlases/sprite_atlas.xml) picked by compass position, falling
    ///        back to the plain wall fill for the (unreachable in practice,
    ///        given isBorder()'s own bounds) case of neither axis being at an
    ///        edge. World Y increases toward the screen's top (confirmed via
    ///        OrthographicCamera's Vulkan NDC-Y-flip compensation - see
    ///        ICamera::lookAt()/OrthographicCamera::recomputeProjection()), so
    ///        the max row is north, not row 0.
    std::string wallRegionFor(const glm::ivec2& cell) const {
        bool isNorth = cell.y == ceGridRows - 1;
        bool isSouth = cell.y == 0;
        bool isWest = cell.x == 0;
        bool isEast = cell.x == ceGridCols - 1;

        std::string region = "cobble.wall.";
        if (isNorth)
            region += "n";
        else if (isSouth)
            region += "s";

        if (isWest)
            region += "w";
        else if (isEast)
            region += "e";

        if (region.ends_with('.')) region = "cobble.wall";

        return region;
    }

    /// @brief Whether the player's collision AABB at `pos` overlaps the
    ///        border, an obstacle cell, or an NPC's cell
    bool collidesAt(const glm::vec2& pos) const {
        glm::vec2 aMin = rectMin(pos, ceCollisionSize);
        glm::vec2 aMax = rectMax(pos, ceCollisionSize);

        // Border is exactly one cell thick (isBorder()), so a rect clamp
        // is equivalent to - but cheaper than - testing every border cell.
        glm::vec2 interiorMin(ceCellSize, ceCellSize);
        glm::vec2 interiorMax((ceGridCols - 1) * ceCellSize, (ceGridRows - 1) * ceCellSize);
        if (aMin.x < interiorMin.x || aMin.y < interiorMin.y || aMax.x > interiorMax.x || aMax.y > interiorMax.y)
            return true;

        for (const auto& obstacle : mObstacleCells) {
            glm::vec2 cMin = rectMin(cellCenter(obstacle.cell), glm::vec2(ceCellSize));
            glm::vec2 cMax = rectMax(cellCenter(obstacle.cell), glm::vec2(ceCellSize));
            if (aabbOverlap(aMin, aMax, cMin, cMax)) return true;
        }

        for (Aello::Physics::Entity npc : mNpcEntities) {
            glm::ivec2 cell = mRegistry.get<GridPosition>(npc).cell;
            glm::vec2 cMin = rectMin(cellCenter(cell), glm::vec2(ceCellSize));
            glm::vec2 cMax = rectMax(cellCenter(cell), glm::vec2(ceCellSize));
            if (aabbOverlap(aMin, aMax, cMin, cMax)) return true;
        }

        return false;
    }

    /// @brief The nearest NPC within ceInteractRadius, or a null Entity if none
    Aello::Physics::Entity adjacentEntity() const {
        Aello::Physics::Entity nearest;
        float nearestDist = ceInteractRadius;
        for (Aello::Physics::Entity npc : mNpcEntities) {
            float dist = glm::distance(mPlayerPosition, cellCenter(mRegistry.get<GridPosition>(npc).cell));
            if (dist <= nearestDist) {
                nearest = npc;
                nearestDist = dist;
            }
        }
        return nearest;
    }

    /// @brief Recenters mOrthoCamera's ortho bounds (a ceViewportCols x
    ///        ceViewportRows window, in world units) on `focus`, clamped so the
    ///        view never scrolls past the map edge - i.e. it only pans while
    ///        the player is farther than half a viewport from the nearest
    ///        border, then holds there instead of showing beyond ceGridCols/
    ///        ceGridRows. Called every onUpdate() with the player sprite's live
    ///        (possibly mid-slide) center, so the camera pans smoothly in step
    ///        with the walk animation rather than snapping per cell.
    void updateCamera(const glm::vec2& focus) {
        float worldWidth = ceGridCols * ceCellSize;
        float worldHeight = ceGridRows * ceCellSize;
        float halfViewportW = (ceViewportCols * ceCellSize) * 0.5f;
        float halfViewportH = (ceViewportRows * ceCellSize) * 0.5f;

        float centerX = worldWidth > ceViewportCols * ceCellSize
                            ? glm::clamp(focus.x, halfViewportW, worldWidth - halfViewportW)
                            : worldWidth * 0.5f;
        float centerY = worldHeight > ceViewportRows * ceCellSize
                            ? glm::clamp(focus.y, halfViewportH, worldHeight - halfViewportH)
                            : worldHeight * 0.5f;

        mOrthoCamera->setBounds(centerX - halfViewportW, centerX + halfViewportW, centerY - halfViewportH,
                                centerY + halfViewportH);
    }

public:
    /// @brief Construct the layer
    /// @param fontAsset Font for the HUD label - must outlive this layer
    /// @param windowWidth The main window's width, in pixels
    /// @param windowHeight The main window's height, in pixels
    /// @param resourceManager Used once here to load this layer's sound
    ///                        effects/materials/atlases - not stored past the
    ///                        constructor
    /// @param audioSystem Plays this layer's sound effects - must outlive this
    ///                    layer
    /// @param audioSettings Read for sfxVolume on every sound effect - must
    ///                       outlive this layer
    /// @param merchantItems The Merchant entity's buyable-items list, also
    ///                       shown by the shop popup shopWindowRoot belongs to -
    ///                       see main.cpp, which builds both from the same list
    /// @param shopWindowRoot The Merchant shop popup's root widget, shown on
    ///                       activate (E while adjacent to the Merchant) - must
    ///                       outlive this layer
    RpgLayer(std::shared_ptr<IFontAsset> fontAsset, uint32_t windowWidth, uint32_t windowHeight,
             ResourceManager& resourceManager, AudioSystem& audioSystem, AudioSettings& audioSettings,
             std::vector<Item> merchantItems, GUI::IWidget* shopWindowRoot)
        : mFontAsset(std::move(fontAsset)), mWindowWidth(windowWidth), mWindowHeight(windowHeight),
          mAudioSystem(audioSystem), mAudioSettings(audioSettings),
          mStepSfx(resourceManager.load<IAudioAsset>("audio/step.wav")),
          mSpriteMaterialAsset(resourceManager.load<IMaterialAsset>("materials/sprite_lit.xml")),
          mFloorMaterialAsset(resourceManager.load<IMaterialAsset>("materials/floor_lit.xml")),
          mSpriteAtlas(resourceManager.load<ITextureAtlasAsset>("atlases/sprite_atlas.xml")),
          mFloorAtlas(resourceManager.load<ITextureAtlasAsset>("atlases/floor_atlas.xml")),
          mFloorNormalAtlas(resourceManager.load<ITextureAtlasAsset>("atlases/floor_atlas_normal.xml")),
          mMerchantItems(std::move(merchantItems)), mShopWindowRoot(shopWindowRoot) {}

    void setPaused(bool paused) override {
        mPaused = paused;
    }
    bool isPaused() const override {
        return mPaused;
    }

    /// @brief Unlike Breakout/Snake, RPG has no score/lives/round state - just
    ///        the player's position, so this can reset immediately (no deferred
    ///        IRenderer& needed, mPlayerSprite/mSpritePipeline are already
    ///        built by onAttach() regardless of whether this layer is
    ///        currently active)
    void reset() override {
        mPlayerPosition = cellCenter(cePlayerStartCell);
        mMoveLeftHeld = mMoveRightHeld = mMoveUpHeld = mMoveDownHeld = false;
        mFacingLeft = false;
        mStepDistanceAccum = 0.0f;
        mPlayerAnimState = PlayerAnimState::Idle;
        if (mPlayerSprite && mSpritePipeline) {
            mPlayerSprite->setCenter(*mSpritePipeline, mPlayerPosition);
            mPlayerSprite->setFlipX(*mSpritePipeline, mFacingLeft);
            if (not mIdleAnim.frames.empty())
                mPlayerSprite->playAnimation(*mSpritePipeline, mIdleAnim.frames, mIdleAnim.frameDuration,
                                             mIdleAnim.loop);
        }
        if (mOrthoCamera) updateCamera(mPlayerPosition);
        LightSet* lights = getLights();
        if (lights && not lights->points.empty())
            lights->points[0].position = glm::vec3(mPlayerPosition, ceLightHeight);
        if (mPlayerShadowCaster) mPlayerShadowCaster->setCenter(mPlayerPosition);
        mInteractionMessage.clear();
    }

    void onAttach(IRenderer& renderer) override {
        // Pipelines come from Materials now (see materials/sprite_lit.xml,
        // materials/floor_lit.xml) instead of hand-built PipelineDescs. The full
        // MaterialInstance is kept (mSpriteMaterial/mFloorMaterial), not just
        // .pipeline - see those members' own doc comment for why.
        mSpriteMaterial = mSpriteMaterialAsset->instantiate(renderer);
        mFloorMaterial = mFloorMaterialAsset->instantiate(renderer);
        mSpritePipeline = mSpriteMaterial.pipeline;
        mFloorPipeline = mFloorMaterial.pipeline;

        // Guards the assumption floor/wall tiles' shared UV relies on:
        // mFloorAtlas/mFloorNormalAtlas are two INDEPENDENTLY packed atlases
        // (see mFloorNormalAtlas's own doc comment for why they can't be one
        // shared atlas), yet each tile bakes only ONE shared UV and uses it to
        // sample both textures in the shader - only correct because both atlases
        // pack the exact same single source image (cobble_tileset.png and its
        // normal-map counterpart), which this engine's shelf-packer places
        // deterministically identically for a single-image atlas. Asserting it
        // live means a future packer change that broke this determinism would
        // fail loud at startup instead of silently misaligning a texture - same
        // pattern AelloTest's LitObjectLayer::onAttach() already uses.
        auto assertSameRegion = [](const UVRect& a, const UVRect& b, const char* key) {
            constexpr float ceEpsilon = 1e-6f;
            bool same = std::abs(a.offset.x - b.offset.x) < ceEpsilon &&
                        std::abs(a.offset.y - b.offset.y) < ceEpsilon && std::abs(a.scale.x - b.scale.x) < ceEpsilon &&
                        std::abs(a.scale.y - b.scale.y) < ceEpsilon;
            if (not same) {
                throw Exceptions::AssetException("Atlas region mismatch for '" + std::string(key) +
                                                 "' - independently-packed floor atlases no longer place "
                                                 "identically, breaking the shared per-vertex UV normal mapping "
                                                 "relies on");
            }
        };
        assertSameRegion(mFloorAtlas->getRegion("cobble.floor"), mFloorNormalAtlas->getRegion("cobble.floor"),
                         "cobble.floor");
        assertSameRegion(mFloorAtlas->getRegion("cobble.wall"), mFloorNormalAtlas->getRegion("cobble.wall"),
                         "cobble.wall");

        // Bounds are a ceViewportCols x ceViewportRows window, not the full
        // ceGridCols x ceGridRows map - updateCamera() below (and every onUpdate())
        // recenters it on the player, so the map only fully fits on screen if
        // it's smaller than the viewport.
        float viewportWidth = ceViewportCols * ceCellSize;
        float viewportHeight = ceViewportRows * ceCellSize;
        mOrthoCamera = std::make_shared<OrthographicCamera>(0.0f, viewportWidth, 0.0f, viewportHeight, 0.1f, 10.0f);
        mOrthoCamera->lookAt(glm::vec3(0.0f, 0.0f, 1.0f), glm::vec3(0.0f, 0.0f, 0.0f));
        setCamera(mOrthoCamera);
        updateCamera(cellCenter(cePlayerStartCell));

        // Lights: a warm "torch" that follows the player (position kept live in
        // onUpdate()) plus two fixed room lights, positioned to match the
        // Guard/Merchant cells addNpc() places below - deliberately not derived
        // from those calls (this runs first), just kept in sync by eye. All 3
        // sit at ceLightHeight (real height above the ground, needed for real
        // shadow casting - see its own doc comment) and cast real shadows
        // (castsShadow = true - matches the engine's own convention of not
        // special-casing static vs. dynamic lights). Ambient is a flat constant
        // baked into the fragment shaders themselves, not part of this LightSet -
        // a top-down scene has no meaningful directional "sun", so only point
        // lights are used here.
        auto lights = std::make_shared<LightSet>();
        PointLight torch;
        torch.position = glm::vec3(cellCenter(cePlayerStartCell), ceLightHeight);
        torch.color = glm::vec3(1.0f, 0.85f, 0.55f);
        torch.intensity = 1.8f;
        torch.range = 5.5f * ceCellSize;
        torch.castsShadow = true;
        lights->points.push_back(torch);

        PointLight merchantTorch;
        merchantTorch.position = glm::vec3(cellCenter(glm::ivec2(4, 9)), ceLightHeight);
        merchantTorch.color = glm::vec3(1.0f, 0.75f, 0.4f);
        merchantTorch.intensity = 1.1f;
        merchantTorch.range = 4.5f * ceCellSize;
        merchantTorch.castsShadow = true;
        lights->points.push_back(merchantTorch);

        PointLight guardTorch;
        guardTorch.position = glm::vec3(cellCenter(glm::ivec2(12, 8)), ceLightHeight);
        guardTorch.color = glm::vec3(1.0f, 0.75f, 0.4f);
        guardTorch.intensity = 1.1f;
        guardTorch.range = 4.5f * ceCellSize;
        guardTorch.castsShadow = true;
        lights->points.push_back(guardTorch);

        setLights(std::move(lights));

        // Point shadow maps: one offscreen cubemap render target + matching
        // depth/distance shadow-cast pipeline per light slot (see
        // mPointShadowMaps/mPointShadowCastPipelines's own doc comment) - mirrors
        // AelloTest::LitObjectLayer::onAttach()'s own setup, point-lights only
        // (RPG has no directional light).
        auto pointShadowCastVertexShader =
            renderer.loadShader(IShader::Stage::Vertex, "shaders/point_shadow_cast_vert.spv");
        auto pointShadowCastFragmentShader =
            renderer.loadShader(IShader::Stage::Fragment, "shaders/point_shadow_cast_frag.spv");
        auto pointShadowCastDesc =
            Aello::PipelineDesc{}.withShader(pointShadowCastVertexShader).withShader(pointShadowCastFragmentShader);
        for (size_t i = 0; i < ceMaxPointLights; ++i) {
            mPointShadowMaps[i] = renderer.createPointShadowMap();
            mPointShadowCastPipelines[i] = renderer.createOffscreenPipeline(pointShadowCastDesc, *mPointShadowMaps[i]);

            std::string bindingName = "PointShadowMap" + std::to_string(i);
            mSpritePipeline->bindTexture(bindingName, mPointShadowMaps[i]->getTexture());
            mFloorPipeline->bindTexture(bindingName, mPointShadowMaps[i]->getTexture());
        }

        // Floor: one small tile per grid cell (including border cells - the
        // wall tiles below draw on top of them, same as the old stretched
        // floor quad being fully covered by the wall bars), each sampling the
        // same "cobble.floor" atlas region - a real tiled floor, not one
        // quad stretched over the whole map.
        UVRect floorUV = mFloorAtlas->getRegion("cobble.floor");
        for (int row = 0; row < ceGridRows; ++row) {
            for (int col = 0; col < ceGridCols; ++col) {
                auto tile = std::make_unique<RSprite>(mFloorPipeline, cellCenter(glm::ivec2(col, row)),
                                                      glm::vec2(ceCellSize), mFloorAtlas, floorUV);
                tile->onInit(renderer);
                mFloorSprites.push_back(std::move(tile));
            }
        }

        // Walls: one tile per border cell, replacing the old 4 stretched bar
        // quads - fixes the same stretching problem the floor had. Each side
        // samples its own region (see wallRegionFor()) rather than one uniform
        // wall tile everywhere, so the border reads as distinct side pieces.
        for (int row = 0; row < ceGridRows; ++row) {
            for (int col = 0; col < ceGridCols; ++col) {
                glm::ivec2 cell(col, row);
                if (not isBorder(cell)) continue;
                auto wall = std::make_unique<RSprite>(mFloorPipeline, cellCenter(cell), glm::vec2(ceCellSize),
                                                      mFloorAtlas, mFloorAtlas->getRegion(wallRegionFor(cell)));
                wall->onInit(renderer);
                mBorderWalls.push_back(std::move(wall));
            }
        }

        // Most obstacles are plain crates; one 3x3 area is instead one seamless
        // chasm/hole - the tileset's own 9-piece pit motif (4 edges + 4 corners +
        // a center hole, see atlases/sprite_atlas.xml), one region per cell.
        // These stay on mSpriteAtlas/mSpritePipeline (not the floor material) -
        // they're obstacle art, not floor/wall, and have no normal-map source.
        UVRect obstacleUV = mSpriteAtlas->getRegion("obstacle");
        mObstacleCells = {
            {{9, 7}, {}},
            {{6, 8}, {}},
            {{9, 4}, {}},
        };
        // ceChasmLayout's own row 0 is the pit's north (screen-top) row, but world
        // Y increases toward the screen's top too (see wallRegionFor()'s own
        // comment) - so row 0 maps to the HIGHEST world row, not the lowest.
        // ceChasmOrigin is the pit's south-west (lowest-row, lowest-col) cell.
        static constexpr glm::ivec2 ceChasmOrigin{2, 5};
        static constexpr std::string_view ceChasmLayout[3][3] = {
            {"obstacle.chasm.nw", "obstacle.chasm.n", "obstacle.chasm.ne"},
            {"obstacle.chasm.w", "blank", "obstacle.chasm.e"},
            {"obstacle.chasm.sw", "obstacle.chasm.s", "obstacle.chasm.se"},
        };
        for (int localRow = 0; localRow < 3; ++localRow) {
            for (int localCol = 0; localCol < 3; ++localCol) {
                glm::ivec2 cell = ceChasmOrigin + glm::ivec2(localCol, 2 - localRow);
                if (ceChasmLayout[localRow][localCol] == "blank") continue;
                mObstacleCells.push_back({cell, ceChasmLayout[localRow][localCol]});
            }
        }

        for (const auto& obstacle : mObstacleCells) {
            if (obstacle.chasmRegion.empty()) {
                auto crate = std::make_unique<RSprite>(mSpritePipeline, cellCenter(obstacle.cell),
                                                       glm::vec2(ceCellSize * 0.9f), mSpriteAtlas, obstacleUV);
                crate->onInit(renderer);
                mObstacleSprites.push_back(std::move(crate));

                // A crate is a raised object, unlike the chasm/pit tiles (holes in
                // the ground, which cast nothing) - gets a real shadow-caster box.
                auto caster =
                    std::make_unique<RShadowCasterBox>(mPointShadowCastPipelines[0], cellCenter(obstacle.cell),
                                                       ceCrateCasterFootprint, ceCrateCasterHeight);
                caster->onInit(renderer);
                mObstacleShadowCasters.push_back(std::move(caster));
                continue;
            }

            // The pit's corner tiles are partly transparent by design (see
            // atlases/sprite_atlas.xml's own comment) - a solid black backing
            // quad drawn first stands in for the void the hole opens onto,
            // instead of letting the floor tile underneath show through it.
            auto voidBacking =
                std::make_unique<RSprite>(mSpritePipeline, cellCenter(obstacle.cell), glm::vec2(ceCellSize),
                                          mSpriteAtlas, mSpriteAtlas->getRegion("white"), glm::vec3(0.0f));
            voidBacking->onInit(renderer);
            mObstacleSprites.push_back(std::move(voidBacking));

            auto corner = std::make_unique<RSprite>(mSpritePipeline, cellCenter(obstacle.cell), glm::vec2(ceCellSize),
                                                    mSpriteAtlas, mSpriteAtlas->getRegion(obstacle.chasmRegion));
            corner->onInit(renderer);
            mObstacleSprites.push_back(std::move(corner));
        }

        mIdleAnim = mSpriteAtlas->getAnimation("soldier.idle");
        mWalkAnim = mSpriteAtlas->getAnimation("soldier.walk");
        mAttackAnims = {
            mSpriteAtlas->getAnimation("soldier.attack01"),
            mSpriteAtlas->getAnimation("soldier.attack02"),
            mSpriteAtlas->getAnimation("soldier.attack03"),
        };

        using namespace Aello::Physics;

        mPlayerPosition = cellCenter(cePlayerStartCell);
        mPlayerEntity = mRegistry.create();
        mRegistry.emplace<Actor>(mPlayerEntity, "Player");
        mPlayerSprite = std::make_unique<RSprite>(mSpritePipeline, mPlayerPosition, glm::vec2(ceCellSize * 0.7f),
                                                  mSpriteAtlas, mIdleAnim.frames[0]);
        mPlayerSprite->onInit(renderer);
        mRegistry.emplace<SpriteRef>(mPlayerEntity, SpriteRef{mPlayerSprite.get()});
        mPlayerShadowCaster = std::make_unique<RShadowCasterBox>(mPointShadowCastPipelines[0], mPlayerPosition,
                                                                 ceActorCasterFootprint, ceActorCasterHeight);
        mPlayerShadowCaster->onInit(renderer);

        // Takes a UVRect (not a region key) so it covers both Guard/Merchant's
        // static regions and the Orc's animated-sheet first frame below.
        auto addNpc = [&](const glm::ivec2& cell, const std::string& name, const UVRect& initialFrame) {
            Entity npc = mRegistry.create();
            mRegistry.emplace<GridPosition>(npc, cell);
            mRegistry.emplace<Actor>(npc, name);
            auto sprite = std::make_unique<RSprite>(mSpritePipeline, cellCenter(cell), glm::vec2(ceCellSize * 0.8f),
                                                    mSpriteAtlas, initialFrame);
            sprite->onInit(renderer);
            mRegistry.emplace<SpriteRef>(npc, SpriteRef{sprite.get()});
            mNpcSprites.push_back(std::move(sprite));
            mNpcEntities.push_back(npc);

            auto caster = std::make_unique<RShadowCasterBox>(mPointShadowCastPipelines[0], cellCenter(cell),
                                                             ceActorCasterFootprint, ceActorCasterHeight);
            caster->onInit(renderer);
            mNpcShadowCasters.push_back(std::move(caster));
            return npc;
        };

        addNpc(glm::ivec2(12, 8), "Guard", mSpriteAtlas->getRegion("guard"));
        Entity merchant = addNpc(glm::ivec2(4, 9), "Merchant", mSpriteAtlas->getRegion("merchant"));
        mRegistry.emplace<Merchant>(merchant, Merchant{mMerchantItems});

        // Orc: idles continuously (see the NPC onUpdate() loop below), cycles
        // Idle/Hurt/Death via E-interact - see onKeyboard().
        mOrcIdleAnim = mSpriteAtlas->getAnimation("orc.idle");
        mOrcHurtAnim = mSpriteAtlas->getAnimation("orc.hurt");
        mOrcDeathAnim = mSpriteAtlas->getAnimation("orc.death");
        mOrcSpriteIndex = mNpcSprites.size();
        mOrcEntity = addNpc(glm::ivec2(7, 4), "Orc", mOrcIdleAnim.frames[0]);
        mNpcSprites[mOrcSpriteIndex]->playAnimation(*mSpritePipeline, mOrcIdleAnim.frames, mOrcIdleAnim.frameDuration,
                                                    mOrcIdleAnim.loop);

        mHud = std::make_unique<ScreenTextLabel>(renderer, *mFontAsset, "Arrow keys to move", glm::vec2(20.0f, 20.0f),
                                                 mWindowWidth, mWindowHeight);
    }

    void onDetach() override {}

    void onDestroy(IRenderer& renderer) override {
        for (auto& tile : mFloorSprites) {
            if (tile) tile->onDestroy(renderer);
        }
        for (auto& wall : mBorderWalls) {
            if (wall) wall->onDestroy(renderer);
        }
        for (auto& obstacle : mObstacleSprites) {
            if (obstacle) obstacle->onDestroy(renderer);
        }
        for (auto& caster : mObstacleShadowCasters) {
            if (caster) caster->onDestroy(renderer);
        }
        for (auto& npcSprite : mNpcSprites) {
            if (npcSprite) npcSprite->onDestroy(renderer);
        }
        for (auto& caster : mNpcShadowCasters) {
            if (caster) caster->onDestroy(renderer);
        }
        if (mPlayerSprite) mPlayerSprite->onDestroy(renderer);
        if (mPlayerShadowCaster) mPlayerShadowCaster->onDestroy(renderer);
        if (mHud) mHud->onDestroy(renderer);
    }

    /// @brief Render every shadow-caster box's geometry into each
    ///        shadow-casting point light's own cubemap shadow map, one face at
    ///        a time - mirrors AelloTest::LitObjectLayer::onShadowPass()'s own
    ///        point-light loop (point-lights only, RPG has no directional
    ///        light). Runs before onRender() every frame (see
    ///        Aello::ILayer::onShadowPass()'s own doc comment), so the shadow
    ///        maps sampled by sprite_lit_frag.hlsl/floor_lit_frag.hlsl in the
    ///        main pass just below are already up to date.
    void onShadowPass(IRenderer& renderer) override {
        LightSet* lights = getLights();
        if (not lights) return;

        size_t pointCount = lights->points.size() < ceMaxPointLights ? lights->points.size() : ceMaxPointLights;
        for (size_t i = 0; i < pointCount; ++i) {
            const PointLight& light = lights->points[i];
            if (not light.castsShadow) continue;

            // Skip whichever caster this particular light is physically attached
            // to (light index 0 = the player's own torch; 1 = the Merchant's own
            // room light, addNpc()'s 2nd call, mNpcShadowCasters index 1; 2 = the
            // Guard's, addNpc()'s 1st call, index 0 - see onAttach()) - a caster
            // sitting right at its own light's base has only ceLightHeight minus
            // its own height (0.4 units) of vertical clearance, so nearly every
            // ray from that light to the surrounding floor grazes across the top
            // of that SAME box and gets incorrectly self-occluded, producing a
            // hard-edged dark region around the caster with light only escaping
            // through a narrow gap - not a real shadow, an artifact of a caster
            // and its own light being essentially co-located.
            bool skipPlayer = (i == 0);
            int skipNpcIndex = (i == 1) ? 1 : (i == 2) ? 0 : -1;

            auto faceMatrices = light.computeFaceViewProjMatrices();
            for (uint32_t face = 0; face < 6; ++face) {
                renderer.beginOffscreenPass(*mPointShadowMaps[i], face);
                mPointShadowCastPipelines[i]->bind(renderer);
                mPointShadowCastPipelines[i]->setPushConstant<glm::mat4>("faceViewProj", faceMatrices[face]);
                mPointShadowCastPipelines[i]->setPushConstant<glm::vec3>("lightPosition", light.position);
                mPointShadowCastPipelines[i]->pushConstants();

                if (not skipPlayer) mPlayerShadowCaster->onShadowPass(*mPointShadowCastPipelines[i]);
                for (size_t n = 0; n < mNpcShadowCasters.size(); ++n) {
                    if (static_cast<int>(n) == skipNpcIndex) continue;
                    mNpcShadowCasters[n]->onShadowPass(*mPointShadowCastPipelines[i]);
                }
                for (auto& caster : mObstacleShadowCasters)
                    caster->onShadowPass(*mPointShadowCastPipelines[i]);

                mPointShadowCastPipelines[i]->unbind(renderer);
                renderer.endOffscreenPass();
            }
        }
    }

    void onRender(IRenderer& renderer) override {
        mFloorPipeline->bind(renderer);
        pushCameraTo(*mFloorPipeline);
        pushLightsTo(*mFloorPipeline);
        for (auto& tile : mFloorSprites)
            tile->onRender(*mFloorPipeline);
        for (auto& wall : mBorderWalls)
            wall->onRender(*mFloorPipeline);
        mFloorPipeline->unbind(renderer);

        mSpritePipeline->bind(renderer);
        pushCameraTo(*mSpritePipeline);
        pushLightsTo(*mSpritePipeline);
        for (auto& obstacle : mObstacleSprites)
            obstacle->onRender(*mSpritePipeline);
        for (auto& npcSprite : mNpcSprites)
            npcSprite->onRender(*mSpritePipeline);
        mPlayerSprite->onRender(*mSpritePipeline);
        mSpritePipeline->unbind(renderer);

        mHud->onRender(renderer);
    }

    void onUpdate(float deltaTime, IRenderer& renderer) override {
        if (mPaused) return;

        mPlayerSprite->onUpdate(deltaTime, *mSpritePipeline);
        for (auto& npcSprite : mNpcSprites)
            npcSprite->onUpdate(deltaTime, *mSpritePipeline);

        glm::vec2 dir(0.0f);
        if (mMoveRightHeld) dir.x += 1.0f;
        if (mMoveLeftHeld) dir.x -= 1.0f;
        if (mMoveUpHeld) dir.y += 1.0f;
        if (mMoveDownHeld) dir.y -= 1.0f;
        bool isMoving = dir.x != 0.0f || dir.y != 0.0f;
        if (isMoving) dir = glm::normalize(dir);

        if (dir.x > 0.0f)
            mFacingLeft = false;
        else if (dir.x < 0.0f)
            mFacingLeft = true;
        if (mPlayerSprite->getFlipX() != mFacingLeft) mPlayerSprite->setFlipX(*mSpritePipeline, mFacingLeft);

        if (mPlayerAnimState == PlayerAnimState::Attack) {
            mAttackElapsed += deltaTime;
            if (mAttackElapsed >= mAttackDuration) {
                mPlayerAnimState = isMoving ? PlayerAnimState::Walk : PlayerAnimState::Idle;
                const AtlasAnimation& anim = isMoving ? mWalkAnim : mIdleAnim;
                mPlayerSprite->playAnimation(*mSpritePipeline, anim.frames, anim.frameDuration, anim.loop);
            } // else stays rooted in place until the swing finishes
        } else {
            PlayerAnimState desired = isMoving ? PlayerAnimState::Walk : PlayerAnimState::Idle;
            if (desired != mPlayerAnimState) {
                mPlayerAnimState = desired;
                const AtlasAnimation& anim = isMoving ? mWalkAnim : mIdleAnim;
                mPlayerSprite->playAnimation(*mSpritePipeline, anim.frames, anim.frameDuration, anim.loop);
            }

            if (isMoving) {
                glm::vec2 delta = dir * ceCePlayerSpeed * deltaTime;
                glm::vec2 beforeMove = mPlayerPosition;

                glm::vec2 tryX(mPlayerPosition.x + delta.x, mPlayerPosition.y);
                if (not collidesAt(tryX)) mPlayerPosition.x = tryX.x;
                glm::vec2 tryY(mPlayerPosition.x, mPlayerPosition.y + delta.y);
                if (not collidesAt(tryY)) mPlayerPosition.y = tryY.y;

                mPlayerSprite->setCenter(*mSpritePipeline, mPlayerPosition);

                mStepDistanceAccum += glm::distance(beforeMove, mPlayerPosition);
                if (mStepDistanceAccum >= ceCellSize) {
                    mStepDistanceAccum -= ceCellSize;
                    mAudioSystem.play(*mStepSfx, mAudioSettings.sfxVolume);
                }
            }
        }

        updateCamera(mPlayerPosition);

        // The torch (points[0], see onAttach()) follows the player every frame,
        // X/Y only - Z stays fixed at ceLightHeight. The two room lights
        // (points[1]/[2]) stay fixed where they were placed.
        LightSet* lights = getLights();
        if (lights && not lights->points.empty())
            lights->points[0].position = glm::vec3(mPlayerPosition, ceLightHeight);

        mPlayerShadowCaster->setCenter(mPlayerPosition);

        mAdjacentEntity = adjacentEntity();
        if (mAdjacentEntity.isNull()) {
            mInteractionMessage.clear();
            mHud->setText(renderer, "Arrow keys to move");
        } else if (not mInteractionMessage.empty()) {
            mHud->setText(renderer, mInteractionMessage);
        } else {
            const std::string& name = mRegistry.get<Actor>(mAdjacentEntity).name;
            mHud->setText(renderer, std::format("You are near: {} (Press E)", name));
        }
    }

    bool onKeyboard(const KeyboardEvent& event) override {
        switch (event.getKey()) {
        case GLFW_KEY_LEFT:
            mMoveLeftHeld = event.getAction() != GLFW_RELEASE;
            return true;
        case GLFW_KEY_RIGHT:
            mMoveRightHeld = event.getAction() != GLFW_RELEASE;
            return true;
        case GLFW_KEY_UP:
            mMoveUpHeld = event.getAction() != GLFW_RELEASE;
            return true;
        case GLFW_KEY_DOWN:
            mMoveDownHeld = event.getAction() != GLFW_RELEASE;
            return true;
        case GLFW_KEY_SPACE:
            if (event.getAction() != GLFW_PRESS) return false;
            if (mPlayerAnimState != PlayerAnimState::Attack) {
                const AtlasAnimation& attack = mAttackAnims[mAttackCycleIndex];
                mAttackCycleIndex = (mAttackCycleIndex + 1) % mAttackAnims.size();
                mAttackDuration = static_cast<float>(attack.frames.size()) * attack.frameDuration;
                mAttackElapsed = 0.0f;
                mPlayerAnimState = PlayerAnimState::Attack;
                mPlayerSprite->playAnimation(*mSpritePipeline, attack.frames, attack.frameDuration, false);
            }
            return true;
        case GLFW_KEY_E:
            if (event.getAction() != GLFW_PRESS) return false;
            if (mAdjacentEntity.isNull()) return false;
            if (mAdjacentEntity == mOrcEntity) {
                mOrcState = static_cast<EnemyDemoState>((static_cast<int>(mOrcState) + 1) % 3);
                const AtlasAnimation& anim = mOrcState == EnemyDemoState::Idle   ? mOrcIdleAnim
                                             : mOrcState == EnemyDemoState::Hurt ? mOrcHurtAnim
                                                                                 : mOrcDeathAnim;
                mNpcSprites[mOrcSpriteIndex]->playAnimation(*mSpritePipeline, anim.frames, anim.frameDuration,
                                                            mOrcState == EnemyDemoState::Idle);
            } else if (mRegistry.tryGet<Merchant>(mAdjacentEntity)) {
                // The Merchant component's presence is the entire "is this entity
                // a merchant" signal - not a name comparison.
                if (mShopWindowRoot) mShopWindowRoot->setVisible(true);
            } else {
                mInteractionMessage =
                    std::format("{}: I have nothing for you.", mRegistry.get<Actor>(mAdjacentEntity).name);
            }
            return true;
        default:
            return false;
        }
    }
};

} // namespace Aello
