/**
 * @file Collision.cpp
 * @author Shodan
 * @brief Axis-aligned bounding box overlap test, shared by every game mode
 * @version 0.1
 * @date 2026-08-18
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "common/Collision.hpp"

namespace Aello {

bool aabbOverlap(const glm::vec2& aMin, const glm::vec2& aMax, const glm::vec2& bMin, const glm::vec2& bMax) {
    return aMin.x <= bMax.x && aMax.x >= bMin.x && aMin.y <= bMax.y && aMax.y >= bMin.y;
}

glm::vec2 rectMin(const glm::vec2& center, const glm::vec2& size) {
    return center - size * 0.5f;
}

glm::vec2 rectMax(const glm::vec2& center, const glm::vec2& size) {
    return center + size * 0.5f;
}

} // namespace Aello
