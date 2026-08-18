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

#include <Aello_Physics/ECS/IComponent.hpp>

#include <glm/glm.hpp>

#include <functional>
#include <string>
#include <vector>

namespace Aello {

/// @brief An entity's position on the tile grid
struct GridPosition : Physics::IComponent {
    glm::ivec2 cell;
};

/// @brief An entity's display name, shown in the HUD when adjacent
struct Actor : Physics::IComponent {
    std::string name;
};

/// @brief Non-owning reference to the RSprite an entity is drawn with -
///        RpgLayer still owns the RSprite itself, for teardown
struct SpriteRef : Physics::IComponent {
    RSprite* sprite = nullptr;
};

/// @brief One item a Merchant can sell - not itself a component, only ever
///        held inside Merchant::items
struct Item {
    std::string name;
    int price = 0;
};

/// @brief Marks an entity as a merchant, with its buyable items
struct Merchant : Physics::IComponent {
    std::vector<Item> items;
};

/// @brief Current/max hit points
struct Health : Physics::IComponent {
    int current = 3;
    int max = 3;
};

/// @brief An EnemyAI's state machine phase - see Enemy::updateAI()/updateDeath()
enum class EnemyAIState { Roam, WaitAtPoint, Chase, Attack, Cooldown, Hurt, Dead };

/// @brief Drives one roaming enemy - see Enemy::updateAI()/updateDeath()/takeDamage()
struct EnemyAI : Physics::IComponent {
    EnemyAIState state = EnemyAIState::Roam;
    glm::vec2 origin{0.0f};
    glm::vec2 targetPoint{0.0f};
    float stateTimer = 0.0f;
    int flashesRemaining = 0;
};

/// @brief Reacts to keyboard events - RpgLayer::onKeyboard() forwards every
///        event to every entity with one of these, instead of handling each
///        entity type itself
struct InputAction : Physics::IComponent {
    std::function<bool(const KeyboardEvent&)> onKey; ///< Returns true if handled
};

} // namespace Aello
