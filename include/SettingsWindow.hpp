/**
 * @file SettingsWindow.hpp
 * @author Shodan
 * @brief A small centered settings popup, reachable from both the main menu and
 *        the pause menu
 * @version 0.1
 * @date 2026-08-12
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include "common/AudioSettings.hpp"
#include "common/MusicController.hpp"

#include <Aello/Renderer/IRenderer.hpp>
#include <Aello/Resource/IFontAsset.hpp>

#include <Aello_GUI/Containers/PanelBuilder.hpp>
#include <Aello_GUI/Core/PopupWindow.hpp>

#include <glm/glm.hpp>

#include <cstdint>
#include <memory>

namespace Aello {

/// @brief Builds a whole Aello::GUI::GUILayer via GUI::PopupWindow whose one
///        Panel - centered, no title bar/border, hidden until opened - is the
///        one settings popup both MainMenuWindow's and PauseMenuLayer's own
///        "Settings" buttons show (setVisible(true)), sharing this single
///        instance rather than each owning a separate one. Four real,
///        functional controls (background brightness, SFX volume, music
///        volume), not placeholders.
class SettingsWindow : public GUI::PopupWindow {
public:
    /// @brief Construct the settings popup and its GUILayer
    /// @param width The main window's width, in pixels
    /// @param height The main window's height, in pixels
    /// @param font Font for this popup's own widget labels - must outlive this
    /// window
    /// @param renderer The renderer the "Background brightness" control adjusts
    ///                  live - must outlive this window
    /// @param audioSettings The "SFX volume" slider writes sfxVolume directly -
    ///                       read fresh by each game layer's own play() calls, so
    ///                       there's nothing else to push live. Must outlive this
    ///                       window.
    /// @param music The "Music volume" slider goes through this instead, so a
    ///               currently-playing track updates live too (see
    ///               MusicController::setVolume()) - must outlive this window
    SettingsWindow(uint32_t width, uint32_t height, std::shared_ptr<IFontAsset> font, IRenderer& renderer,
                   AudioSettings& audioSettings, MusicController& music)
        : PopupWindow(width, height, std::move(font)) {
        constexpr glm::vec2 kPanelSize(260.0f, 320.0f);
        glm::vec2 panelPos((static_cast<float>(width) - kPanelSize.x) * 0.5f,
                           (static_cast<float>(height) - kPanelSize.y) * 0.5f);

        auto panel = GUI::PanelBuilder(mFont)
                         .rect(GUI::Rect{panelPos, kPanelSize})
                         .vertical(8.0f)
                         .label("Settings")
                         .label("Background brightness:")
                         .numberInput(0.05, 0.02, 0.0, 1.0,
                                      [&renderer](double value) {
                                          float brightness = static_cast<float>(value);
                                          renderer.setClearColor(glm::vec4(brightness, brightness, brightness, 1.0f));
                                      })
                         .label("SFX volume:")
                         .slider(audioSettings.sfxVolume, 0.05, 0.0, 1.0,
                                 [&audioSettings](double value) {
                                     audioSettings.sfxVolume = static_cast<float>(value);
                                 })
                         .label("Music volume:")
                         .slider(audioSettings.musicVolume, 0.05, 0.0, 1.0,
                                 [&music](double value) {
                                     music.setVolume(static_cast<float>(value));
                                 })
                         .closeButton("Close")
                         .build();

        setRoot(std::move(panel));
        mRoot->setVisible(false);
    }
};

} // namespace Aello
