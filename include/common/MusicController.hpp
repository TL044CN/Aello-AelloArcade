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

/// @brief Starts/pauses/resumes/stops a single looping background music track,
///        shared across all three games (one track, not per-game)
/// @details start()/stop() go through Aello::AudioSystem::playLooping()/stop(),
///          which destroys the underlying voice outright - a later start()
///          always begins from the beginning. pause()/resume() instead go
///          through AudioSystem::pause()/resume(), which leave the voice alive
///          and just halt/continue it in place, so resume() genuinely continues
///          from wherever pause() left off.
class MusicController {
private:
    AudioSystem& mAudioSystem;
    std::shared_ptr<IAudioAsset> mTrack;
    AudioSettings& mSettings;
    AudioSystem::Handle mHandle = 0;

public:
    /// @param audioSystem Plays the track - must outlive this controller
    /// @param track The music to loop
    /// @param settings Read for musicVolume on every start(), and kept in sync by
    ///                 setVolume() - must outlive this controller
    MusicController(AudioSystem& audioSystem, std::shared_ptr<IAudioAsset> track, AudioSettings& settings)
        : mAudioSystem(audioSystem), mTrack(std::move(track)), mSettings(settings) {}

    /// @brief Start the track looping from the beginning - if a voice from an
    ///        earlier start() is still around (paused or not), it's discarded
    ///        first via stop()
    void start() {
        stop();
        mHandle = mAudioSystem.playLooping(*mTrack, mSettings.musicVolume);
    }

    /// @brief Pause in place - resume() continues from exactly here
    void pause() {
        mAudioSystem.pause(mHandle);
    }

    /// @brief Resume from wherever pause() left off
    void resume() {
        mAudioSystem.resume(mHandle);
    }

    /// @brief Stop and discard the voice entirely - a later start() begins fresh,
    ///        not from here (see pause()/resume() for position-preserving)
    void stop() {
        mAudioSystem.stop(mHandle);
        mHandle = 0;
    }

    /// @brief Update the shared music volume, applying it live if currently
    ///        playing or paused (see Aello::AudioSystem::setVolume())
    /// @param volume Linear volume multiplier (1.0 = the track's natural volume)
    void setVolume(float volume) {
        mSettings.musicVolume = volume;
        mAudioSystem.setVolume(mHandle, volume);
    }
};

} // namespace Aello
