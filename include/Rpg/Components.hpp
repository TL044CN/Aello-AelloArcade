/**
 * @file Components.hpp
 * @author Shodan
 * @brief ECS components for RpgLayer's player/guard/merchant entities
 * @version 0.1
 * @date 2026-08-14
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include <Aello/Renderer/Renderables/SpriteRenderable.hpp>

#include <glm/glm.hpp>

#include <string>
#include <vector>

namespace Aello {

/// @brief An entity's position on RpgLayer's tile grid
/// @details Deliberately not Aello::Physics::Transform - the RPG's canonical
///          state is an integer cell, not continuous world-space; Transform is
///          shaped for PhysicsWorld's AABB/collision math, which nothing here
///          uses (RPG movement is discrete grid-cell stepping, not simulated).
struct GridPosition {
    glm::ivec2 cell;
};

/// @brief An entity's display name, shown in the HUD when the player is
///        adjacent to it
struct Actor {
    std::string name;
};

/// @brief Non-owning reference to the RSprite an entity is drawn with
/// @details Non-owning deliberately: Aello::Physics::Registry's ComponentPool
///          has no destroy/teardown hook, so a component that owned the
///          renderable would never get its onDestroy(renderer) called through
///          the registry. RpgLayer keeps owning the actual RSprite instances
///          directly (for teardown), the same way it already owns every other
///          renderable it builds - this is purely what the render loop
///          iterates.
struct SpriteRef {
    RSprite* sprite = nullptr;
};

/// @brief One item a Merchant entity can show in its buyable-items list
/// @details No purchase/currency logic - there is no inventory/gold system
///          anywhere in this codebase yet, so `price` is display-only for now.
struct Item {
    std::string name;
    int price = 0;
};

/// @brief Marks an entity as a merchant, with the items it offers
/// @details The presence of this component (checked via
///          Registry::tryGet<Merchant>()) is the entire "is this entity a
///          merchant" signal RpgLayer's activate-interaction uses - not a name
///          string comparison.
struct Merchant {
    std::vector<Item> items;
};

} // namespace Aello
