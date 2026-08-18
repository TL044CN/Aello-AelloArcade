/**
 * @file Npc.cpp
 * @author Shodan
 * @brief Self-contained, static (non-moving) NPC for RpgLayer
 * @version 0.1
 * @date 2026-08-18
 *
 * @copyright Copyright (c) 2026
 *
 */

#include "Rpg/Npc.hpp"

#include "Rpg/Components.hpp"

namespace Aello {

Npc::Npc(std::shared_ptr<IPipeline> pipeline, std::shared_ptr<ITextureAtlasAsset> atlasAsset, const UVRect& uvRect,
         const glm::vec2& center, const glm::vec2& size, std::string name, const glm::ivec2& cell,
         const glm::vec3& color)
    : RSprite(std::move(pipeline), center, size, std::move(atlasAsset), uvRect, color), mCell(cell),
      mName(std::move(name)) {}

void Npc::attachEntity(IRenderer& renderer, Aello::Physics::Registry& registry) {
    onInit(renderer);

    mEntity = registry.create();
    registry.emplace<GridPosition>(mEntity, mCell);
    registry.emplace<Actor>(mEntity, mName);
    registry.emplace<SpriteRef>(mEntity, this);
}

Aello::Physics::Entity Npc::entity() const {
    return mEntity;
}

const glm::ivec2& Npc::cell() const {
    return mCell;
}

const std::string& Npc::name() const {
    return mName;
}

} // namespace Aello
