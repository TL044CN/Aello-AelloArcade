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

#include <Aello_GUI/Containers/Panel.hpp>
#include <Aello_GUI/Controls/Button.hpp>
#include <Aello_GUI/Controls/Label.hpp>
#include <Aello_GUI/Core/PopupWindow.hpp>
#include <Aello_GUI/Layout/BoxSizer.hpp>

#include <GLFW/glfw3.h>
#include <glm/glm.hpp>

#include <cstdint>
#include <memory>

namespace Aello {

/// @brief Builds a whole Aello::GUI::GUILayer via GUI::PopupWindow (mirrors
///        GuiDemoWindow's own shape) whose one Panel, centered on the window
///        with no title bar/border (a plain Aello::GUI::Panel, not a Window -
///        see Panel's own doc comment), offers "Breakout"/"Snake"/"RPG" buttons
///        plus "Settings" - each mode button hides this menu immediately (see
///        getRoot(), which the caller uses to re-show it once a game returns to
///        the main menu via the pause menu).
class MainMenuWindow : public GUI::PopupWindow {
public:
    /// @brief Construct the main menu and its GUILayer
    /// @param width The main window's width, in pixels
    /// @param height The main window's height, in pixels
    /// @param menuFont Font for the menu's own widget labels - must outlive this
    ///                 window
    /// @param sceneManager The scene manager this menu's mode buttons drive -
    ///                     must outlive this window
    /// @param settingsPanel The settings popup this menu's "Settings" button
    ///                      shows - must outlive this window
    /// @param window The application window this menu's "Quit" button closes -
    ///               must outlive this window
    /// @param music Started by each mode button - must outlive this window
    MainMenuWindow(uint32_t width, uint32_t height, std::shared_ptr<IFontAsset> menuFont,
                   SceneManagerLayer& sceneManager, GUI::IWidget* settingsPanel, IWindow& window,
                   MusicController& music)
        : PopupWindow(width, height, std::move(menuFont)) {
        constexpr glm::vec2 cePanelSize(220.0f, 310.0f);
        glm::vec2 panelPos((static_cast<float>(width) - cePanelSize.x) * 0.5f,
                           (static_cast<float>(height) - cePanelSize.y) * 0.5f);

        auto panel = std::make_unique<GUI::Panel>();

        GUI::IWidget* panelPtr = panel.get();
        panel->setRect(GUI::Rect{panelPos, cePanelSize});
        panel->setSizer(std::make_unique<GUI::BoxSizer>(GUI::Orientation::Vertical));

        panel->addChild(std::make_unique<GUI::Label>(mFont, "Aello Arcade"), 0.0f, 8.0f);

        auto addModeButton = [&](const char* label, size_t sceneIndex) {
            auto button = std::make_unique<GUI::Button>(mFont, label);
            button->setOnClick([panelPtr, &sceneManager, sceneIndex, &music]() {
                sceneManager.activateScene(sceneIndex);
                panelPtr->setVisible(false);
                music.start();
            });
            panel->addChild(std::move(button), 0.0f, 8.0f);
        };
        addModeButton("Breakout", 1);
        addModeButton("Snake", 2);
        addModeButton("RPG", 3);

        auto settingsButton = std::make_unique<GUI::Button>(mFont, "Settings");
        settingsButton->setOnClick([settingsPanel]() {
            settingsPanel->setVisible(true);
        });
        panel->addChild(std::move(settingsButton), 0.0f, 8.0f);

        auto quitButton = std::make_unique<GUI::Button>(mFont, "Quit");
        quitButton->setOnClick([&window]() {
            glfwSetWindowShouldClose(static_cast<GLFWwindow*>(window.getNativeWindow()), GLFW_TRUE);
        });
        panel->addChild(std::move(quitButton), 0.0f, 8.0f);

        setRoot(std::move(panel));
    }
};

} // namespace Aello
