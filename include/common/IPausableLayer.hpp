/**
 * @file IPausableLayer.hpp
 * @author Shodan
 * @brief A game layer whose simulation can be frozen without hiding it
 * @version 0.1
 * @date 2026-08-12
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include <Aello/Renderer/ILayer.hpp>

namespace Aello {

/// @brief A layer whose simulation can be frozen independently of rendering.
class IPausableLayer : public ILayer {
public:
    /// @brief Freeze or resume the layer's simulation.
    /// @param paused True to stop updates from advancing simulation.
    virtual void setPaused(bool paused) = 0;

    /// @brief Whether the layer's simulation is currently frozen.
    virtual bool isPaused() const = 0;

    /// @brief Reset the layer to its initial state.
    virtual void reset() = 0;
};

} // namespace Aello
