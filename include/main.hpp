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
    /// @brief Live-adjustable SFX/music volume - a plain default-constructed
    ///        member (needs nothing from onInit()'s runtime state), referenced by
    ///        every game layer, MusicController, and SettingsWindow's sliders for
    ///        the application's whole lifetime.
    Aello::AudioSettings mAudioSettings;

    /// @brief Owned here (not a local in onInit()) since Aello::PauseMenuLayer
    ///        keeps a reference to it for the application's whole lifetime -
    ///        a stack-local in onInit() would dangle the moment onInit() returns,
    ///        same class of bug as MainMenuWindow/SettingsWindow capturing `this`
    ///        used to have (see MainMenuWindow.hpp's own doc comment on that).
    std::unique_ptr<Aello::MusicController> mMusic;

public:
    /// @brief Initializes the application
    /// @details Builds the window/renderer, all three game layers, the scene
    ///          manager grouping them, and the always-visible main menu window.
    void onInit() override;

    /// @brief Updates every active layer
    /// @param deltaTime The time elapsed since the last update
    void onUpdate(float deltaTime) override;

    /// @brief Shuts down the application
    void onShutdown() override;
};

AELLO_APPLICATION(MyApp)
