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

/// @brief Shared audio volume levels.
struct AudioSettings {
    float sfxVolume = 0.7f;
    float musicVolume = 0.4f;
};

} // namespace Aello
