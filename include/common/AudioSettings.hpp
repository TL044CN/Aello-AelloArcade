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
///        and read from wherever audio is actually played
/// @details sfxVolume is read fresh at the moment each game layer calls
///          play(), so a slider change takes effect on the very next sound
///          effect. musicVolume can be adjusted live instead - see
///          MusicController::setVolume().
struct AudioSettings {
    float sfxVolume = 0.7f;
    float musicVolume = 0.4f;
};

} // namespace Aello
