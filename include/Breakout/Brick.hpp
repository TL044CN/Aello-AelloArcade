/**
 * @file Brick.hpp
 * @author Shodan
 * @brief Self-contained destructible brick for BreakoutLayer
 * @version 0.1
 * @date 2026-08-16
 *
 * @copyright Copyright (c) 2026
 *
 */

#pragma once

#include <Aello/Renderer/Renderables/SpriteRenderable.hpp>

#include <Aello/ECS/Entity.hpp>
#include <Aello/ECS/IComponent.hpp>
#include <Aello/ECS/Transform.hpp>
#include <Aello/Renderer/IPipeline.hpp>
#include <Aello/Renderer/UVRect.hpp>

#include <Aello_Physics/Components/Colliders.hpp>
#include <Aello_Physics/Components/RigidBody.hpp>
#include <Aello_Physics/PhysicsWorld.hpp>

#include <glm/glm.hpp>

#include <cstdint>
#include <functional>
#include <vector>

namespace Aello::Breakout {

/// @brief Points a physics Entity back at the Brick that owns it
struct BrickRef : Aello::IComponent {
    class Brick* brick = nullptr;
};

/// @brief A destructible brick sprite and physics entity.
class Brick : public Aello::RSprite {
private:
    std::vector<UVRect> mStateUVs;
    uint8_t mMaxHits;
    uint8_t mCurrentHits;
    glm::vec3 mBaseColor;

    Aello::Entity mEntity;
    std::function<void(Brick&)> mOnBreakCallback;

public:
    struct ConstructionParams {
        std::shared_ptr<IPipeline> pipeline;            ///< Pipeline to render through.
        std::shared_ptr<ITextureAtlasAsset> atlasAsset; ///< Texture atlas asset.
        std::vector<UVRect> stateUVs;                   ///< UV rectangles for damage states.
        glm::vec2 center;                               ///< Initial center position.
        glm::vec2 size;                                 ///< Brick size.
        glm::vec3 baseColor;                            ///< Base color.
        uint8_t maxHits;                                ///< Maximum hits before break.
    };

    /// @brief Construct a brick.
    /// @param params Construction parameters.
    Brick(const ConstructionParams& params);

    /// @brief Register the brick's physics entity.
    void attachPhysics(Aello::Physics::PhysicsWorld& world, const glm::vec3& colliderHalfExtents);

    Aello::Entity entity() const;
    uint8_t maxHits() const;
    uint8_t currentHits() const;
    bool isAlive() const;
    const glm::vec3& baseColor() const;

    /// @brief Apply one hit to the brick.
    /// @return True if this hit broke the brick.
    bool onHit(IPipeline& pipeline, Aello::Physics::PhysicsWorld& world);

    /// @brief Reset to full hits and undamaged state.
    void reset(IPipeline& pipeline, Aello::Physics::PhysicsWorld& world, const glm::vec3& colliderHalfExtents);

    /// @brief Set the callback when the brick breaks.
    void setOnBreak(std::function<void(Brick&)> callback);
};

} // namespace Aello::Breakout
