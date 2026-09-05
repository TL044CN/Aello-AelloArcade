/**
 * @file main.hpp
 * @author Shodan
 * @brief Aello Arcade application declaration
 * @version 0.1
 * @date 2026-08-12
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include "common/AudioSettings.hpp"
#include "common/MusicController.hpp"

#include <Aello/Aello.hpp>

#include <memory>

class MyApp : public Aello::Application {
private:
    /// @brief Live audio volume settings.
    Aello::AudioSettings mAudioSettings;

    /// @brief The application's music controller.
    std::unique_ptr<Aello::MusicController> mMusic;

public:
    /// @brief Initialize the application.
    void onInit() override;

    /// @brief Update all active layers.
    /// @param deltaTime The elapsed time since the last update in seconds.
    void onUpdate(float deltaTime) override;

    /// @brief Shut down the application.
    void onShutdown() override;
};

AELLO_APPLICATION(MyApp)
