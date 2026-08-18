/**
 * @file Npc.hpp
 * @author Shodan
 * @brief Self-contained, static (non-moving) NPC for RpgLayer
 * @version 0.1
 * @date 2026-08-18
 *
 * @copyright Copyright (c) 2026
 *
 */

#pragma once

#include <Aello/Renderer/Renderables/SpriteRenderable.hpp>

#include <Aello/Renderer/IPipeline.hpp>
#include <Aello/Renderer/UVRect.hpp>

#include <Aello_Physics/ECS/Entity.hpp>
#include <Aello_Physics/ECS/Registry.hpp>

#include <glm/glm.hpp>

#include <string>

namespace Aello {

/// @brief A grid-locked, static NPC
class Npc : public Aello::RSprite {
protected:
    Aello::Physics::Entity mEntity;
    glm::ivec2 mCell;
    std::string mName;

public:
    Npc(std::shared_ptr<IPipeline> pipeline, std::shared_ptr<ITextureAtlasAsset> atlasAsset, const UVRect& uvRect,
        const glm::vec2& center, const glm::vec2& size, std::string name, const glm::ivec2& cell,
        const glm::vec3& color = glm::vec3(1.0f));

    /// @brief Registers GridPosition/Actor/SpriteRef components in `registry`
    void attachEntity(IRenderer& renderer, Aello::Physics::Registry& registry);

    Aello::Physics::Entity entity() const;
    const glm::ivec2& cell() const;
    const std::string& name() const;
};

} // namespace Aello
