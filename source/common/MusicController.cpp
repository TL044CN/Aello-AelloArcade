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

MusicController::MusicController(std::shared_ptr<IAudioAsset> track, AudioSettings& settings)
    : mTrack(std::move(track)), mSettings(settings) {}

void MusicController::start() {
    stop();
    mHandle = Audio::instance().playLooping(*mTrack, mSettings.musicVolume);
}

void MusicController::pause() {
    Audio::instance().pause(mHandle);
}

void MusicController::resume() {
    Audio::instance().resume(mHandle);
}

void MusicController::stop() {
    Audio::instance().stop(mHandle);
    mHandle = 0;
}

void MusicController::setVolume(float volume) {
    mSettings.musicVolume = volume;
    Audio::instance().setVolume(mHandle, volume);
}

} // namespace Aello
