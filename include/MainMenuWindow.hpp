/**
 * @file MainMenuWindow.hpp
 * @author Shodan
 * @brief The centered main menu offering a choice of game mode
 * @version 0.1
 * @date 2026-08-12
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include "common/MusicController.hpp"
#include <Aello/Renderer/SceneManagerLayer.hpp>

#include <Aello/Core/IWindow.hpp>
#include <Aello/Resource/IFontAsset.hpp>

#include <Aello_GUI/Containers/PanelBuilder.hpp>
#include <Aello_GUI/Core/PopupWindow.hpp>

#include <GLFW/glfw3.h>
#include <glm/glm.hpp>

#include <cstdint>
#include <memory>

namespace Aello {

/// @brief Main menu popup with mode selection buttons.
class MainMenuWindow : public GUI::PopupWindow {
public:
    /// @brief Construct the main menu.
    /// @param width Main window width in pixels.
    /// @param height Main window height in pixels.
    /// @param menuFont Font for menu labels.
    /// @param sceneManager Scene manager for mode buttons.
    /// @param settingsPanel Settings popup to show.
    /// @param window Application window.
    /// @param music Music controller.
    MainMenuWindow(uint32_t width, uint32_t height, std::shared_ptr<IFontAsset> menuFont,
                   SceneManagerLayer& sceneManager, GUI::IWidget* settingsPanel, IWindow& window,
                   MusicController& music)
        : PopupWindow(width, height, std::move(menuFont)) {
        constexpr glm::vec2 cePanelSize(220.0f, 310.0f);
        glm::vec2 panelPos((static_cast<float>(width) - cePanelSize.x) * 0.5f,
                           (static_cast<float>(height) - cePanelSize.y) * 0.5f);

        GUI::PanelBuilder builder(mFont);
        GUI::IWidget* panelPtr = builder.root();

        builder.rect(GUI::Rect{panelPos, cePanelSize}).vertical(8.0f).label("Aello Arcade");

        auto addModeButton = [&](const char* label, size_t sceneIndex) {
            builder.button(label, [panelPtr, &sceneManager, sceneIndex, &music]() {
                sceneManager.activateScene(sceneIndex);
                panelPtr->setVisible(false);
                music.start();
            });
        };
        addModeButton("Breakout", 1);
        addModeButton("Snake", 2);
        addModeButton("RPG", 3);

        builder.button("Settings", [settingsPanel]() {
            settingsPanel->setVisible(true);
        });
        builder.button("Quit", [&window]() {
            glfwSetWindowShouldClose(static_cast<GLFWwindow*>(window.getNativeWindow()), GLFW_TRUE);
        });

        setRoot(builder.build());
    }
};

} // namespace Aello
