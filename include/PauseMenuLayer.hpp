/**
 * @file PauseMenuLayer.hpp
 * @author Shodan
 * @brief ESC-toggled pause menu, freezing whichever game is currently active
 * @version 0.1
 * @date 2026-08-12
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include "common/IPausableLayer.hpp"
#include "common/MusicController.hpp"
#include <Aello/Renderer/SceneManagerLayer.hpp>

#include <Aello/Event/InputEvent_fwd.hpp>
#include <Aello/Event/KeyboardEvent.hpp>
#include <Aello/Renderer/ILayer.hpp>
#include <Aello/Renderer/IRenderer.hpp>
#include <Aello/Resource/IFontAsset.hpp>

#include <Aello_GUI/Containers/Panel.hpp>
#include <Aello_GUI/Controls/Button.hpp>
#include <Aello_GUI/Controls/Label.hpp>
#include <Aello_GUI/Core/GUILayer.hpp>
#include <Aello_GUI/Layout/BoxSizer.hpp>

#include <GLFW/glfw3.h>
#include <glm/glm.hpp>

#include <cstdint>
#include <memory>
#include <vector>

namespace Aello {

/// @brief ESC opens/closes this menu while a game is active; while open, every
/// game
///        layer is frozen (see IPausableLayer) but stays drawn, and every other
///        key is swallowed so it can't leak through to the paused game
///        underneath
/// @details Owns its own internal GUI::GUILayer (composition, not a separate
/// pushed
///          layer - every ILayer method below just forwards to it) purely so
///          this one class can also intercept the raw ESC key, which isn't a
///          GUI concern at all. Its panel is a plain Aello::GUI::Panel (no
///          title bar), centered, hidden until opened.
class PauseMenuLayer : public ILayer {
private:
    std::unique_ptr<GUI::GUILayer> mGuiLayer;
    GUI::IWidget* mPanel = nullptr;

    SceneManagerLayer& mSceneManager;
    std::vector<IPausableLayer*> mGameLayers;
    GUI::IWidget* mMainMenuPanel;
    GUI::IWidget* mSettingsPanel;
    MusicController& mMusic;
    bool mPaused = false;

    /// @brief Unpause state only - does NOT touch music, since backToMainMenu()
    ///        below also calls this but wants the opposite (stopped, not resumed)
    ///        music state. Callers that mean "the player is continuing to play"
    ///        (the Resume button, ESC while already paused) call mMusic.resume()
    ///        themselves right after calling this.
    void resume() {
        mPaused = false;
        mPanel->setVisible(false);
        for (IPausableLayer* layer : mGameLayers)
            layer->setPaused(false);
    }

    void backToMainMenu() {
        resume();
        for (IPausableLayer* layer : mGameLayers)
            layer->reset();
        mMusic.stop();
        mSceneManager.activateScene(0);
        mMainMenuPanel->setVisible(true);
    }

public:
    /// @brief Construct the pause menu and its internal GUILayer
    /// @param width The main window's width, in pixels
    /// @param height The main window's height, in pixels
    /// @param font Font for this menu's own widget labels - must outlive this
    ///             layer
    /// @param sceneManager Used for "Main Menu" (activateScene(0)) and to tell
    ///                     whether a game is even active (nothing to pause on
    ///                     the blank main menu screen) - must outlive this layer
    /// @param gameLayers Every pausable game layer - frozen/resumed together
    ///                   regardless of which one is actually active, since an
    ///                   inactive layer's own onUpdate()/onRender() never run
    ///                   anyway (see Application::run()'s isActive() gating)
    /// @param mainMenuPanel Re-shown by "Main Menu" - must outlive this layer
    /// @param settingsPanel Shown by "Settings" - must outlive this layer
    /// @param music Paused (in place) while paused, resumed by Resume/ESC-close,
    ///              and stopped outright by "Main Menu" - must outlive this
    ///              layer
    PauseMenuLayer(uint32_t width, uint32_t height, std::shared_ptr<IFontAsset> font, SceneManagerLayer& sceneManager,
                   std::vector<IPausableLayer*> gameLayers, GUI::IWidget* mainMenuPanel, GUI::IWidget* settingsPanel,
                   MusicController& music)
        : mSceneManager(sceneManager), mGameLayers(std::move(gameLayers)), mMainMenuPanel(mainMenuPanel),
          mSettingsPanel(settingsPanel), mMusic(music) {
        mGuiLayer = std::make_unique<GUI::GUILayer>(width, height, font);

        constexpr glm::vec2 kPanelSize(220.0f, 220.0f);
        glm::vec2 panelPos((static_cast<float>(width) - kPanelSize.x) * 0.5f,
                           (static_cast<float>(height) - kPanelSize.y) * 0.5f);

        auto panel = std::make_unique<GUI::Panel>();
        panel->setRect(GUI::Rect{panelPos, kPanelSize});
        panel->setSizer(std::make_unique<GUI::BoxSizer>(GUI::Orientation::Vertical));

        panel->addChild(std::make_unique<GUI::Label>(font, "Paused"), 0.0f, 8.0f);

        auto resumeButton = std::make_unique<GUI::Button>(font, "Resume");
        resumeButton->setOnClick([this]() {
            resume();
            mMusic.resume();
        });
        panel->addChild(std::move(resumeButton), 0.0f, 8.0f);

        auto settingsButton = std::make_unique<GUI::Button>(font, "Settings");
        settingsButton->setOnClick([this]() {
            mSettingsPanel->setVisible(true);
        });
        panel->addChild(std::move(settingsButton), 0.0f, 8.0f);

        auto mainMenuButton = std::make_unique<GUI::Button>(font, "Main Menu");
        mainMenuButton->setOnClick([this]() {
            backToMainMenu();
        });
        panel->addChild(std::move(mainMenuButton), 0.0f, 8.0f);

        mPanel = mGuiLayer->addWidget(std::move(panel));
        mPanel->setVisible(false);
    }

    void onAttach(IRenderer& renderer) override {
        mGuiLayer->onAttach(renderer);
    }

    void onDetach() override {
        mGuiLayer->onDetach();
    }

    void onDestroy(IRenderer& renderer) override {
        mGuiLayer->onDestroy(renderer);
    }

    void onRender(IRenderer& renderer) override {
        mGuiLayer->onRender(renderer);
    }

    void onUpdate(float deltaTime, IRenderer& renderer) override {
        mGuiLayer->onUpdate(deltaTime, renderer);
    }

    bool onCursorMove(const CursorEvent& event) override {
        return mGuiLayer->onCursorMove(event);
    }

    bool onMouseButton(const MouseButtonEvent& event) override {
        return mGuiLayer->onMouseButton(event);
    }

    bool onMouseScroll(const MouseScrollEvent& event) override {
        return mGuiLayer->onMouseScroll(event);
    }

    bool onChar(const CharEvent& event) override {
        return mGuiLayer->onChar(event);
    }

    bool onWindowResize(const WindowResizeEvent& event) override {
        return mGuiLayer->onWindowResize(event);
    }

    /// @brief ESC opens the menu (only while a game is active) or closes it if
    ///        already open; every other key is swallowed while open so it can't
    ///        reach the paused game layer underneath
    bool onKeyboard(const KeyboardEvent& event) override {
        if (event.getKey() == GLFW_KEY_ESCAPE && event.getAction() == GLFW_PRESS) {
            if (mPaused) {
                resume();
                mMusic.resume();
            } else if (mSceneManager.getActiveIndex() != 0) {
                mPaused = true;
                mPanel->setVisible(true);
                for (IPausableLayer* layer : mGameLayers)
                    layer->setPaused(true);
                mMusic.pause();
            } else {
                return false; // on the blank main-menu scene - nothing to pause
            }
            return true;
        }

        if (mPaused) {
            mGuiLayer->onKeyboard(event);
            return true;
        }
        return false;
    }
};

} // namespace Aello
