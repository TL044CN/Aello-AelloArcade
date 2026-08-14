/**
 * @file Collision.hpp
 * @author Shodan
 * @brief Axis-aligned bounding box overlap test, shared by every game mode
 * @version 0.1
 * @date 2026-08-12
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include <glm/glm.hpp>

namespace Aello {

/// @brief Test whether two axis-aligned rectangles overlap
/// @param aMin The first rectangle's minimum (bottom-left) corner
/// @param aMax The first rectangle's maximum (top-right) corner
/// @param bMin The second rectangle's minimum (bottom-left) corner
/// @param bMax The second rectangle's maximum (top-right) corner
/// @return True if the rectangles overlap (edge-touching counts as overlapping)
inline bool aabbOverlap(const glm::vec2& aMin, const glm::vec2& aMax, const glm::vec2& bMin, const glm::vec2& bMax) {
    return aMin.x <= bMax.x && aMax.x >= bMin.x && aMin.y <= bMax.y && aMax.y >= bMin.y;
}

/// @brief Get a center+size rectangle's minimum (bottom-left) corner
inline glm::vec2 rectMin(const glm::vec2& center, const glm::vec2& size) {
    return center - size * 0.5f;
}

/// @brief Get a center+size rectangle's maximum (top-right) corner
inline glm::vec2 rectMax(const glm::vec2& center, const glm::vec2& size) {
    return center + size * 0.5f;
}

} // namespace Aello
