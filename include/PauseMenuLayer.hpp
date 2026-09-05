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

#include <Aello_GUI/Containers/PanelBuilder.hpp>
#include <Aello_GUI/Core/GUILayer.hpp>

#include <GLFW/glfw3.h>
#include <glm/glm.hpp>

#include <cstdint>
#include <memory>
#include <vector>

namespace Aello {

/// @brief A pause menu that opens with ESC and freezes the active game layer.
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
    /// @brief Construct the pause menu.
    /// @param width Main window width in pixels.
    /// @param height Main window height in pixels.
    /// @param font Font for menu labels.
    /// @param sceneManager Scene manager.
    /// @param gameLayers Pausable game layers.
    /// @param mainMenuPanel Main menu panel to show on "Main Menu".
    /// @param settingsPanel Settings panel to show.
    /// @param music Music controller.
    PauseMenuLayer(uint32_t width, uint32_t height, std::shared_ptr<IFontAsset> font, SceneManagerLayer& sceneManager,
                   std::vector<IPausableLayer*> gameLayers, GUI::IWidget* mainMenuPanel, GUI::IWidget* settingsPanel,
                   MusicController& music)
        : mSceneManager(sceneManager), mGameLayers(std::move(gameLayers)), mMainMenuPanel(mainMenuPanel),
          mSettingsPanel(settingsPanel), mMusic(music) {
        mGuiLayer = std::make_unique<GUI::GUILayer>(width, height, font);

        constexpr glm::vec2 kPanelSize(220.0f, 220.0f);
        glm::vec2 panelPos((static_cast<float>(width) - kPanelSize.x) * 0.5f,
                           (static_cast<float>(height) - kPanelSize.y) * 0.5f);

        auto panel = GUI::PanelBuilder(font)
                         .rect(GUI::Rect{panelPos, kPanelSize})
                         .vertical(8.0f)
                         .label("Paused")
                         .button("Resume",
                                 [this]() {
                                     resume();
                                     mMusic.resume();
                                 })
                         .button("Settings",
                                 [this]() {
                                     mSettingsPanel->setVisible(true);
                                 })
                         .button("Main Menu",
                                 [this]() {
                                     backToMainMenu();
                                 })
                         .build();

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

    /// @brief Toggle the pause menu with ESC.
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
