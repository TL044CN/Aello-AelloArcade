/**
 * @file AudioSettings.hpp
 * @author Shodan
 * @brief Shared, live-adjustable SFX/music volume levels
 * @version 0.1
 * @date 2026-08-13
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

namespace Aello {

/// @brief Shared volume levels, mutated by SettingsWindow's SFX/Music sliders
/// and
///        read from wherever audio is actually played
/// @details SFX has no persistent per-call handle (Aello::AudioSystem::play()
/// is
///          fire-and-forget), so there's nothing to live-adjust once a sound
///          effect has started - sfxVolume is instead read fresh at the moment
///          each game layer calls play(), so a slider change takes effect on
///          the very next sound effect. musicVolume works differently (see
///          MusicController::setVolume()) since music is a long-lived looping
///          voice that CAN be adjusted live.
///          A plain struct rather than a class with setters: every mutation
///          site already funnels through a single GUI::NumberInput::setOnChange
///          callback, so there's no invariant here worth guarding behind one.
struct AudioSettings {
    float sfxVolume = 0.7f;
    float musicVolume = 0.4f;
};

} // namespace Aello
