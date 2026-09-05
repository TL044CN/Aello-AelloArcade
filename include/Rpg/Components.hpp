/**
 * @file Components.hpp
 * @author Shodan
 * @brief ECS components for RpgLayer's entities
 * @version 0.1
 * @date 2026-08-14
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include <Aello/Event/KeyboardEvent.hpp>
#include <Aello/Renderer/Renderables/SpriteRenderable.hpp>

#include <Aello/ECS/IComponent.hpp>

#include <glm/glm.hpp>

#include <functional>
#include <string>
#include <vector>

namespace Aello {

/// @brief Entity position on the tile grid.
struct GridPosition : IComponent {
    glm::ivec2 cell;
};

/// @brief Entity display name.
struct Actor : IComponent {
    std::string name;
};

/// @brief Non-owning reference to the entity's sprite.
struct SpriteRef : IComponent {
    RSprite* sprite = nullptr;
};

/// @brief An item for sale by a Merchant.
struct Item {
    std::string name;
    int price = 0;
};

/// @brief Marks an entity as a merchant.
struct Merchant : IComponent {
    std::vector<Item> items;
};

/// @brief Current and maximum hit points.
struct Health : IComponent {
    int current = 3;
    int max = 3;
};

/// @brief Enemy AI state machine phase.
enum class EnemyAIState { Roam, WaitAtPoint, Chase, Attack, Cooldown, Hurt, Dead };

/// @brief Drives enemy behavior.
struct EnemyAI : IComponent {
    EnemyAIState state = EnemyAIState::Roam;
    glm::vec2 origin{0.0f};
    glm::vec2 targetPoint{0.0f};
    float stateTimer = 0.0f;
    int flashesRemaining = 0;
};

/// @brief Keyboard event handler.
struct InputAction : IComponent {
    std::function<bool(const KeyboardEvent&)> onKey; ///< Returns true if handled.
};

} // namespace Aello
