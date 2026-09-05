/**
 * @file MusicController.hpp
 * @author Shodan
 * @brief Starts/pauses/resumes/stops the single shared background music track
 * @version 0.1
 * @date 2026-08-13
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include "AudioSettings.hpp"

#include <Aello/Core/AudioSystem.hpp>
#include <Aello/Resource/IAudioAsset.hpp>

#include <memory>

namespace Aello {

/// @brief Manages a looping background music track.
class MusicController {
private:
    AudioSystem& mAudioSystem;
    std::shared_ptr<IAudioAsset> mTrack;
    AudioSettings& mSettings;
    AudioSystem::Handle mHandle = 0;

public:
    /// @param audioSystem Audio system that plays the track.
    /// @param track The music file to loop.
    /// @param settings Audio settings to read volume from.
    MusicController(AudioSystem& audioSystem, std::shared_ptr<IAudioAsset> track, AudioSettings& settings);

    /// @brief Start the track looping from the beginning.
    void start();

    /// @brief Pause the track in place.
    void pause();

    /// @brief Resume the track from where pause stopped.
    void resume();

    /// @brief Stop the track.
    void stop();

    /// @brief Update the music volume.
    /// @param volume Volume multiplier where 1.0 is the natural volume.
    void setVolume(float volume);
};

} // namespace Aello
