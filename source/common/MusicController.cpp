/**
 * @file MusicController.cpp
 * @author Shodan
 * @brief Starts/pauses/resumes/stops the single shared background music track
 * @version 0.1
 * @date 2026-08-18
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "common/MusicController.hpp"

namespace Aello {

MusicController::MusicController(AudioSystem& audioSystem, std::shared_ptr<IAudioAsset> track, AudioSettings& settings)
    : mAudioSystem(audioSystem), mTrack(std::move(track)), mSettings(settings) {}

void MusicController::start() {
    stop();
    mHandle = mAudioSystem.playLooping(*mTrack, mSettings.musicVolume);
}

void MusicController::pause() {
    mAudioSystem.pause(mHandle);
}

void MusicController::resume() {
    mAudioSystem.resume(mHandle);
}

void MusicController::stop() {
    mAudioSystem.stop(mHandle);
    mHandle = 0;
}

void MusicController::setVolume(float volume) {
    mSettings.musicVolume = volume;
    mAudioSystem.setVolume(mHandle, volume);
}

} // namespace Aello
