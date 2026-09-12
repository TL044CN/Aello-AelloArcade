/**
 * @file RpgLayer.cpp
 * @author Shodan
 * @brief A small, self-contained top-down "RPG-like" walk-around demo
 * @version 0.1
 * @date 2026-08-12
 *
 * @copyright Copyright (c) 2026
 *
 */

#include "Rpg/RpgLayer.hpp"

#include "common/Collision.hpp"

#include <Aello/Core/Exceptions.hpp>
#include <Aello/Renderer/IRenderer.hpp>
#include <Aello/Renderer/IShader.hpp>
#include <Aello/Renderer/Light.hpp>
#include <Aello/Renderer/LightRegistry.hpp>
#include <Aello/Renderer/PipelineDesc.hpp>
#include <Aello/Renderer/Scene/DrawCommand.hpp>
#include <Aello/Renderer/VertexBuffer.hpp>

#include <glm/gtc/matrix_transform.hpp>

#include <GLFW/glfw3.h>

#include <array>
#include <cmath>
#include <format>

namespace Aello {

namespace {

/// @brief The 36 corner positions of a unit cube spanning [-0.5, 0.5] on each
///        axis, as a non-indexed triangle list
std::array<glm::vec3, 36> unitCubePositions() {
    const glm::vec3 c[8] = {{-0.5f, -0.5f, -0.5f}, {0.5f, -0.5f, -0.5f}, {0.5f, 0.5f, -0.5f}, {-0.5f, 0.5f, -0.5f},
                            {-0.5f, -0.5f, 0.5f},  {0.5f, -0.5f, 0.5f},  {0.5f, 0.5f, 0.5f},  {-0.5f, 0.5f, 0.5f}};
    const int f[6][4] = {{0, 1, 2, 3}, {5, 4, 7, 6}, {4, 5, 1, 0}, {6, 7, 3, 2}, {4, 0, 3, 7}, {1, 5, 6, 2}};
    std::array<glm::vec3, 36> vertices{};
    for (int face = 0; face < 6; ++face) {
        const int* q = f[face];
        const glm::vec3 tri[6] = {c[q[0]], c[q[1]], c[q[2]], c[q[0]], c[q[2]], c[q[3]]};
        for (int i = 0; i < 6; ++i)
            vertices[static_cast<std::size_t>(face * 6 + i)] = tri[i];
    }
    return vertices;
}

} // namespace

RpgLayer::RpgLayer(std::shared_ptr<IFontAsset> fontAsset, uint32_t windowWidth, uint32_t windowHeight,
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

void RpgLayer::setPaused(bool paused) {
    mPaused = paused;
}

bool RpgLayer::isPaused() const {
    return mPaused;
}

void RpgLayer::reset() {
    glm::vec2 startPosition = cellCenter(cePlayerStartCell);
    if (mPlayer && mSpritePipeline) mPlayer->reset(*mSpritePipeline, startPosition);
    if (mOrthoCamera) updateCamera(startPosition);
    LightSet* lights = getLights();
    if (lights) {
        auto points = lights->pointLights();
        if (not points.empty()) points[0]->position = glm::vec3(startPosition, ceLightHeight);
    }
    mInteractionMessage.clear();
}

glm::vec2 RpgLayer::cellCenter(const glm::ivec2& cell) const {
    return glm::vec2((static_cast<float>(cell.x) + 0.5f) * ceCellSize,
                     (static_cast<float>(cell.y) + 0.5f) * ceCellSize);
}

glm::ivec2 RpgLayer::worldToCell(const glm::vec2& position) const {
    return glm::ivec2(static_cast<int>(std::floor(position.x / ceCellSize)),
                      static_cast<int>(std::floor(position.y / ceCellSize)));
}

bool RpgLayer::isBorder(const glm::ivec2& cell) const {
    return cell.x <= 0 || cell.x >= ceGridCols - 1 || cell.y <= 0 || cell.y >= ceGridRows - 1;
}

bool RpgLayer::isObstacle(const glm::ivec2& cell) const {
    if (isBorder(cell)) return true;
    for (const auto& obstacle : mObstacleCells) {
        if (obstacle.cell == cell) return true;
    }
    return false;
}

std::string RpgLayer::wallRegionFor(const glm::ivec2& cell) const {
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

bool RpgLayer::collidesAt(const glm::vec2& pos) const {
    glm::vec2 aMin = rectMin(pos, ceCollisionSize);
    glm::vec2 aMax = rectMax(pos, ceCollisionSize);

    glm::vec2 interiorMin(ceCellSize, ceCellSize);
    glm::vec2 interiorMax((ceGridCols - 1) * ceCellSize, (ceGridRows - 1) * ceCellSize);
    if (aMin.x < interiorMin.x || aMin.y < interiorMin.y || aMax.x > interiorMax.x || aMax.y > interiorMax.y)
        return true;

    for (const auto& obstacle : mObstacleCells) {
        glm::vec2 cMin = rectMin(cellCenter(obstacle.cell), glm::vec2(ceCellSize));
        glm::vec2 cMax = rectMax(cellCenter(obstacle.cell), glm::vec2(ceCellSize));
        if (aabbOverlap(aMin, aMax, cMin, cMax)) return true;
    }

    for (const auto& npc : mNpcs) {
        glm::vec2 cMin = rectMin(cellCenter(npc->cell()), glm::vec2(ceCellSize));
        glm::vec2 cMax = rectMax(cellCenter(npc->cell()), glm::vec2(ceCellSize));
        if (aabbOverlap(aMin, aMax, cMin, cMax)) return true;
    }

    return false;
}

Aello::Entity RpgLayer::adjacentEntity() const {
    Aello::Entity nearest;
    float nearestDist = ceInteractRadius;
    for (const auto& npc : mNpcs) {
        float dist = glm::distance(mPlayer->getCenter(), cellCenter(npc->cell()));
        if (dist <= nearestDist) {
            nearest = npc->entity();
            nearestDist = dist;
        }
    }
    return nearest;
}

Enemy* RpgLayer::nearestLivingEnemy(const glm::vec2& from, float radius) {
    Enemy* nearest = nullptr;
    float nearestDist = radius;
    for (auto& enemy : mEnemies) {
        if (not enemy->canBeTargeted()) continue;
        float dist = glm::distance(from, enemy->getCenter());
        if (dist <= nearestDist) {
            nearest = enemy.get();
            nearestDist = dist;
        }
    }
    return nearest;
}

glm::vec2 RpgLayer::pickSpawnPoint() {
    std::uniform_int_distribution<int> colDist(1, ceGridCols - 2);
    std::uniform_int_distribution<int> rowDist(1, ceGridRows - 2);
    for (int attempt = 0; attempt < 30; ++attempt) {
        glm::ivec2 cell(colDist(mRng), rowDist(mRng));
        if (isObstacle(cell)) continue;
        glm::vec2 candidate = cellCenter(cell);
        if (mPlayer && glm::distance(candidate, mPlayer->getCenter()) < ceEnemySpawnMinPlayerDistance) continue;
        return candidate;
    }
    return cellCenter(glm::ivec2(ceGridCols / 2, ceGridRows / 2));
}

void RpgLayer::spawnEnemy(IRenderer& renderer, const glm::vec2& spawnPoint) {
    auto enemy = std::make_unique<Enemy>(
        mSpritePipeline, spawnPoint, glm::vec2(ceCellSize * 0.8f), mSpriteAtlas->getAnimation("orc.idle"),
        mSpriteAtlas->getAnimation("orc.walk"), mSpriteAtlas->getAnimation("orc.attack01"),
        mSpriteAtlas->getAnimation("orc.hurt"), mSpriteAtlas->getAnimation("orc.death"));
    enemy->attachEntity(renderer, mRegistry, ceEnemyMaxHealth);
    mEnemies.push_back(std::move(enemy));
}

void RpgLayer::updateCamera(const glm::vec2& focus) {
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

void RpgLayer::onAttach(IRenderer& renderer) {
    mRenderer = &renderer;

    mSpriteMaterial = mSpriteMaterialAsset->instantiate(renderer);
    mFloorMaterial = mFloorMaterialAsset->instantiate(renderer);
    mSpritePipeline = mSpriteMaterial.pipeline;
    mFloorPipeline = mFloorMaterial.pipeline;

    auto assertSameRegion = [](const UVRect& a, const UVRect& b, const char* key) {
        constexpr float ceEpsilon = 1e-6f;
        bool same = std::abs(a.offset.x - b.offset.x) < ceEpsilon && std::abs(a.offset.y - b.offset.y) < ceEpsilon &&
                    std::abs(a.scale.x - b.scale.x) < ceEpsilon && std::abs(a.scale.y - b.scale.y) < ceEpsilon;
        if (not same) {
            throw Exceptions::AssetException("Atlas region mismatch for '" + std::string(key) +
                                             "' - independently-packed floor atlases no longer place identically");
        }
    };
    assertSameRegion(mFloorAtlas->getRegion("cobble.floor"), mFloorNormalAtlas->getRegion("cobble.floor"),
                     "cobble.floor");
    assertSameRegion(mFloorAtlas->getRegion("cobble.wall"), mFloorNormalAtlas->getRegion("cobble.wall"), "cobble.wall");

    mFloorNormalMap = mFloorNormalAtlas->instantiate(*mFloorPipeline, "NormalMap", ITexture::Filter::Nearest);

    float viewportWidth = ceViewportCols * ceCellSize;
    float viewportHeight = ceViewportRows * ceCellSize;
    mOrthoCamera = std::make_shared<VulkanOrthographicCamera>(0.0f, viewportWidth, 0.0f, viewportHeight, 0.1f, 10.0f);
    mOrthoCamera->lookAt(glm::vec3(0.0f, 0.0f, 1.0f), glm::vec3(0.0f, 0.0f, 0.0f));
    setCamera(mOrthoCamera);
    updateCamera(cellCenter(cePlayerStartCell));

    auto lights = std::make_shared<LightSet>();
    auto torch = std::make_shared<PointLight>();
    torch->position = glm::vec3(cellCenter(cePlayerStartCell), ceLightHeight);
    torch->color = glm::vec3(1.0f, 0.85f, 0.55f);
    torch->intensity = 1.8f;
    torch->range = 5.5f * ceCellSize;
    torch->castsShadow = true;
    mPlayerTorch = torch;
    lights->lights.push_back(torch);

    auto merchantTorch = std::make_shared<PointLight>();
    merchantTorch->position = glm::vec3(cellCenter(glm::ivec2(4, 9)), ceLightHeight);
    merchantTorch->color = glm::vec3(1.0f, 0.75f, 0.4f);
    merchantTorch->intensity = 1.1f;
    merchantTorch->range = 4.5f * ceCellSize;
    merchantTorch->castsShadow = true;
    mMerchantTorch = merchantTorch;
    lights->lights.push_back(merchantTorch);

    auto guardTorch = std::make_shared<PointLight>();
    guardTorch->position = glm::vec3(cellCenter(glm::ivec2(12, 8)), ceLightHeight);
    guardTorch->color = glm::vec3(1.0f, 0.75f, 0.4f);
    guardTorch->intensity = 1.1f;
    guardTorch->range = 4.5f * ceCellSize;
    guardTorch->castsShadow = true;
    mGuardTorch = guardTorch;
    lights->lights.push_back(guardTorch);

    setLights(std::move(lights));

    initShadows(renderer);
    registerShadowReceiver(mSpritePipeline);
    registerShadowReceiver(mFloorPipeline);

    mProxyBox = mSpritePipeline->createVertexBuffer(36, BufferUsage::Static);
    for (const glm::vec3& position : unitCubePositions()) {
        auto element = mProxyBox->createElement();
        element.setName("input.position", position);
    }
    mSpritePipeline->uploadVertexBuffer(mProxyBox);

    setShadowCastFilter([this](const LightRegistry::ActiveShadow& shadow, std::size_t casterIndex) {
        const IRenderable* caster = mShadowCasters[casterIndex];
        if (shadow.light == mPlayerTorch) return caster != mPlayer.get();
        if (shadow.light == mMerchantTorch || shadow.light == mGuardTorch) {
            for (const auto& npc : mNpcs)
                if (caster == npc.get()) return false;
        }
        return true;
    });

    UVRect floorUV = mFloorAtlas->getRegion("cobble.floor");
    for (int row = 0; row < ceGridRows; ++row) {
        for (int col = 0; col < ceGridCols; ++col) {
            auto tile = std::make_unique<RSprite>(mFloorPipeline, cellCenter(glm::ivec2(col, row)),
                                                  glm::vec2(ceCellSize), mFloorAtlas, floorUV);
            tile->onInit(renderer);
            mFloorSprites.push_back(std::move(tile));
        }
    }

    for (int row = 0; row < ceGridRows; ++row) {
        for (int col = 0; col < ceGridCols; ++col) {
            glm::ivec2 cell(col, row);
            if (not isBorder(cell)) continue;
            auto wall = std::make_unique<RSprite>(mFloorPipeline, cellCenter(cell), glm::vec2(ceCellSize), mFloorAtlas,
                                                  mFloorAtlas->getRegion(wallRegionFor(cell)));
            wall->onInit(renderer);
            mBorderWalls.push_back(std::move(wall));
        }
    }

    UVRect obstacleUV = mSpriteAtlas->getRegion("obstacle");
    mObstacleCells = {
        {{9, 7}, {}},
        {{6, 8}, {}},
        {{9, 4}, {}},
    };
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
            continue;
        }

        auto voidBacking = std::make_unique<RSprite>(mSpritePipeline, cellCenter(obstacle.cell), glm::vec2(ceCellSize),
                                                     mSpriteAtlas, mSpriteAtlas->getRegion("white"), glm::vec3(0.0f));
        voidBacking->onInit(renderer);
        mObstacleSprites.push_back(std::move(voidBacking));

        auto corner = std::make_unique<RSprite>(mSpritePipeline, cellCenter(obstacle.cell), glm::vec2(ceCellSize),
                                                mSpriteAtlas, mSpriteAtlas->getRegion(obstacle.chasmRegion));
        corner->onInit(renderer);
        mObstacleSprites.push_back(std::move(corner));
    }

    AtlasAnimation idleAnim = mSpriteAtlas->getAnimation("soldier.idle");
    AtlasAnimation walkAnim = mSpriteAtlas->getAnimation("soldier.walk");
    std::array<AtlasAnimation, 3> attackAnims = {
        mSpriteAtlas->getAnimation("soldier.attack01"),
        mSpriteAtlas->getAnimation("soldier.attack02"),
        mSpriteAtlas->getAnimation("soldier.attack03"),
    };
    AtlasAnimation orcIdleAnim = mSpriteAtlas->getAnimation("orc.idle");

    auto onFireProjectile = [this](const glm::vec2& position, const glm::vec2& direction) {
        if (not mRenderer) return;
        glm::vec2 startPosition = position + direction * (ceCellSize * 0.4f);
        auto arrow = std::make_unique<Projectile>(mSpritePipeline, startPosition, direction * ceProjectileSpeed,
                                                  ceProjectileSize, mSpriteAtlas->getRegion("arrow"), glm::vec3(1.0f));
        arrow->onInit(*mRenderer);
        arrow->setFlipX(*mSpritePipeline, direction.x < 0.0f);
        mProjectiles.push_back(std::move(arrow));
    };
    auto onMeleeAttack = [this]() {
        if (Enemy* target = nearestLivingEnemy(mPlayer->getCenter(), ceMeleeRange))
            target->takeDamage(ceMeleeDamage, *mSpritePipeline);
    };

    glm::vec2 playerStart = cellCenter(cePlayerStartCell);
    mPlayer = std::make_unique<Player>(mSpritePipeline, mSpriteAtlas, playerStart, glm::vec2(ceCellSize * 0.7f),
                                       idleAnim, walkAnim, attackAnims, ceCePlayerSpeed, ceProjectileAttackIndex,
                                       ceProjectileFireFrame, onFireProjectile, onMeleeAttack);
    mPlayer->attachEntity(renderer, mRegistry);
    mRegistry.emplace<InputAction>(mPlayer->entity(), [this](const KeyboardEvent& event) {
        return mPlayer->onKeyboard(event, *mSpritePipeline);
    });

    glm::ivec2 guardCell(12, 8);
    auto guard = std::make_unique<Npc>(mSpritePipeline, mSpriteAtlas, idleAnim.frames[0], cellCenter(guardCell),
                                       glm::vec2(ceCellSize * 0.8f), "Guard", guardCell, ceNpcRedTint);
    guard->attachEntity(renderer, mRegistry);
    Entity guardEntity = guard->entity();
    mRegistry.emplace<InputAction>(guardEntity, [this, guardEntity](const KeyboardEvent& event) {
        if (event.getAction() != GLFW_PRESS || event.getKey() != GLFW_KEY_E) return false;
        if (mAdjacentEntity != guardEntity) return false;
        mInteractionMessage = std::format("{}: I have nothing for you.", mRegistry.get<Actor>(guardEntity).name);
        return true;
    });
    mNpcs.push_back(std::move(guard));

    glm::ivec2 merchantCell(4, 9);
    auto merchant =
        std::make_unique<Npc>(mSpritePipeline, mSpriteAtlas, orcIdleAnim.frames[0], cellCenter(merchantCell),
                              glm::vec2(ceCellSize * 0.8f), "Merchant", merchantCell, ceNpcRedTint);
    merchant->attachEntity(renderer, mRegistry);
    Entity merchantEntity = merchant->entity();
    mRegistry.emplace<Merchant>(merchantEntity, mMerchantItems);
    mRegistry.emplace<InputAction>(merchantEntity, [this, merchantEntity](const KeyboardEvent& event) {
        if (event.getAction() != GLFW_PRESS || event.getKey() != GLFW_KEY_E) return false;
        if (mAdjacentEntity != merchantEntity) return false;
        if (mShopWindowRoot) mShopWindowRoot->setVisible(true);
        return true;
    });
    mNpcs.push_back(std::move(merchant));

    for (int i = 0; i < ceInitialEnemyCount; ++i) {
        spawnEnemy(renderer, pickSpawnPoint());
    }

    mHud = std::make_unique<ScreenTextLabel>(renderer, *mFontAsset, "Arrow keys to move", glm::vec2(20.0f, 20.0f),
                                             mWindowWidth, mWindowHeight);
}

void RpgLayer::onDetach() {}

void RpgLayer::onDestroy(IRenderer& renderer) {
    for (auto& tile : mFloorSprites) {
        if (tile) tile->onDestroy(renderer);
    }
    for (auto& wall : mBorderWalls) {
        if (wall) wall->onDestroy(renderer);
    }
    for (auto& obstacle : mObstacleSprites) {
        if (obstacle) obstacle->onDestroy(renderer);
    }
    for (auto& npc : mNpcs) {
        if (npc) npc->onDestroy(renderer);
    }
    for (auto& enemy : mEnemies) {
        if (enemy) enemy->onDestroy(renderer);
    }
    if (mPlayer) mPlayer->onDestroy(renderer);
    for (auto& projectile : mProjectiles) {
        if (projectile) projectile->onDestroy(renderer);
    }
    if (mHud) mHud->onDestroy(renderer);
    if (mProxyBox && mSpritePipeline) mSpritePipeline->destroyVertexBuffer(mProxyBox);
    ILayer::onDestroy(renderer);
}

void RpgLayer::collectShadowCasters(DrawList& out) {
    mShadowCasters.clear();
    if (not mProxyBox) return;

    auto add = [&](const IRenderable* identity, const glm::vec2& center, const glm::vec2& footprint, float height) {
        DrawCommand command;
        command.vertexBuffer = mProxyBox.get();
        command.worldMatrix = glm::translate(glm::mat4(1.0f), glm::vec3(center, height * 0.5f)) *
                              glm::scale(glm::mat4(1.0f), glm::vec3(footprint, height));
        command.worldBounds =
            Aabb::fromCenterExtents(glm::vec3(center, height * 0.5f), glm::vec3(footprint * 0.5f, height * 0.5f));
        out.push_back(std::move(command));
        mShadowCasters.push_back(identity);
    };

    if (mPlayer) add(mPlayer.get(), mPlayer->getCenter(), ceActorCasterFootprint, ceActorCasterHeight);
    for (const auto& npc : mNpcs)
        add(npc.get(), cellCenter(npc->cell()), ceActorCasterFootprint, ceActorCasterHeight);
    for (const auto& enemy : mEnemies) {
        if (enemy->isVisible()) add(enemy.get(), enemy->getCenter(), ceActorCasterFootprint, ceActorCasterHeight);
    }
    for (const auto& obstacle : mObstacleCells) {
        if (obstacle.chasmRegion.empty())
            add(nullptr, cellCenter(obstacle.cell), ceCrateCasterFootprint, ceCrateCasterHeight);
    }
}

void RpgLayer::onSceneRender(IRenderer& renderer) {
    mFloorPipeline->bind(renderer);
    pushCameraTo(*mFloorPipeline, renderer);
    pushLightsTo(*mFloorPipeline);
    for (auto& tile : mFloorSprites)
        Aello::submitDrawCommands(*mFloorPipeline, *tile);
    for (auto& wall : mBorderWalls)
        Aello::submitDrawCommands(*mFloorPipeline, *wall);
    mFloorPipeline->unbind(renderer);

    mSpritePipeline->bind(renderer);
    pushCameraTo(*mSpritePipeline, renderer);
    pushLightsTo(*mSpritePipeline);
    for (auto& obstacle : mObstacleSprites)
        Aello::submitDrawCommands(*mSpritePipeline, *obstacle);
    for (auto& npc : mNpcs)
        Aello::submitDrawCommands(*mSpritePipeline, *npc);
    for (auto& enemy : mEnemies) {
        if (enemy->isVisible()) Aello::submitDrawCommands(*mSpritePipeline, *enemy);
    }
    Aello::submitDrawCommands(*mSpritePipeline, *mPlayer);
    for (auto& projectile : mProjectiles)
        Aello::submitDrawCommands(*mSpritePipeline, *projectile);
    mSpritePipeline->unbind(renderer);
}

void RpgLayer::onRender(IRenderer& renderer) {
    mHud->onRender(renderer);
}

void RpgLayer::onUpdate(float deltaTime, IRenderer& renderer) {
    if (mPaused) return;

    for (auto& npc : mNpcs)
        npc->onUpdate(deltaTime, *mSpritePipeline);
    mPlayer->onUpdate(deltaTime, *mSpritePipeline);
    for (auto& enemy : mEnemies)
        enemy->onUpdate(deltaTime, *mSpritePipeline);

    bool stepped = mPlayer->update(deltaTime, *mSpritePipeline, ceCellSize, [this](const glm::vec2& pos) {
        return collidesAt(pos);
    });
    if (stepped) mAudioSystem.play(*mStepSfx, mAudioSettings.sfxVolume);

    updateCamera(mPlayer->getCenter());

    LightSet* lights = getLights();
    if (lights) {
        auto points = lights->pointLights();
        if (not points.empty()) points[0]->position = glm::vec3(mPlayer->getCenter(), ceLightHeight);
    }

    for (size_t i = 0; i < mProjectiles.size();) {
        bool expired = mProjectiles[i]->update(deltaTime, *mSpritePipeline, ceProjectileMaxRange);
        Enemy* hitEnemy = nearestLivingEnemy(mProjectiles[i]->getCenter(), ceProjectileHitRadius);
        if (hitEnemy) hitEnemy->takeDamage(ceProjectileDamage, *mSpritePipeline);

        if (hitEnemy || expired) {
            mProjectiles[i]->onDestroy(renderer);
            mProjectiles.erase(mProjectiles.begin() + static_cast<std::ptrdiff_t>(i));
        } else {
            ++i;
        }
    }

    auto blocked = [this](const glm::vec2& pos) {
        return collidesAt(pos);
    };
    for (size_t i = 0; i < mEnemies.size();) {
        mEnemies[i]->updateAI(deltaTime, *mSpritePipeline, mPlayer->getCenter(), blocked, mRng, ceEnemyAIConfig);
        if (mEnemies[i]->updateDeath(deltaTime, ceEnemyDeathConfig)) {
            mEnemies[i]->onDestroy(renderer);
            mRegistry.destroy(mEnemies[i]->entity());
            mEnemies.erase(mEnemies.begin() + static_cast<std::ptrdiff_t>(i));
            mRespawnTimers.push_back(ceEnemyRespawnDelay);
        } else {
            ++i;
        }
    }

    for (size_t i = 0; i < mRespawnTimers.size();) {
        mRespawnTimers[i] -= deltaTime;
        if (mRespawnTimers[i] <= 0.0f) {
            spawnEnemy(renderer, pickSpawnPoint());
            mRespawnTimers.erase(mRespawnTimers.begin() + static_cast<std::ptrdiff_t>(i));
        } else {
            ++i;
        }
    }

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

bool RpgLayer::onKeyboard(const KeyboardEvent& event) {
    bool handled = false;
    mRegistry.each<InputAction>([&](Aello::Entity, InputAction& action) {
        if (action.onKey(event)) handled = true;
    });
    return handled;
}

} // namespace Aello
