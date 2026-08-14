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

/// @brief An ILayer whose simulation (movement/physics/timers) can be frozen
///        independently of whether it's drawn, and reset back to its starting
///        state
/// @details ILayer::setActive(false) stops BOTH onUpdate() and onRender() (see
///          Application::run()'s loop, which gates both behind isActive()) -
///          using it for "paused" would make the game vanish behind the pause
///          menu instead of staying visible, frozen, the way a real pause menu
///          usually looks. Each of Breakout/Snake/RpgLayer implements this by
///          checking isPaused() at the top of its own onUpdate() and returning
///          immediately if true, leaving the last rendered frame's state
///          exactly as it was.
class IPausableLayer : public ILayer {
public:
    /// @brief Freeze or resume this layer's simulation
    /// @param paused True to stop onUpdate() from advancing anything
    virtual void setPaused(bool paused) = 0;

    /// @brief Whether this layer's simulation is currently frozen
    virtual bool isPaused() const = 0;

    /// @brief Reset this layer back to a fresh starting state (score/lives/
    ///        position/etc.), as if just attached
    /// @details Called on every game layer - not just whichever is currently
    ///          active - whenever PauseMenuLayer's "Main Menu" button returns to
    ///          the main menu, so re-entering any of them later always starts
    ///          clean rather than resuming a stale mid-round/game-over state.
    ///          Safe to call on an inactive layer (Application::run()'s loop only
    ///          gates onUpdate()/onRender(), not direct method calls like this).
    virtual void reset() = 0;
};

} // namespace Aello
