/**
 * @file main.cpp
 * @author Shodan
 * @brief Aello Arcade application implementation
 * @version 0.1
 * @date 2026-08-12
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "main.hpp"

#include "Breakout/BreakoutLayer.hpp"
#include "MainMenuWindow.hpp"
#include "PauseMenuLayer.hpp"
#include "Rpg/MerchantShopWindow.hpp"
#include "Rpg/RpgLayer.hpp"
#include "SettingsWindow.hpp"
#include "Snake/SnakeLayer.hpp"
#include <Aello/Renderer/SceneManagerLayer.hpp>

#include <Aello/Core/Config.hpp>
#include <Aello/Platform/GLFW/GLFWWindow.hpp>
#include <Aello/Platform/Vulkan/VulkanRenderer.hpp>
#include <Aello/Resource/IAudioAsset.hpp>
#include <Aello/Resource/IFontAsset.hpp>

#if AELLO_DEBUG_BUILD
#include <Aello_GUI/Core/ImGuiLayer.hpp>
#include <Aello_GUI/Debug/AssetPreviewLayer.hpp>
#include <Aello_GUI/Debug/DebugMenuLayer.hpp>
#endif

#include <GLFW/glfw3.h>

void MyApp::onInit() {
    mName = "Aello Arcade";
    mSize = {1000, 750};

    mWindow = std::make_unique<Aello::GLFWWindow>(Aello::GLFWWindow::Hints{{GLFW_CLIENT_API, GLFW_NO_API}});

    const auto& [width, height] = mSize;
    mWindow->init(width, height, mName);

    auto& renderer =
        createRenderer<Aello::VulkanRenderer>(getWindow<Aello::GLFWWindow>(), Aello::PresentModePreference::VSync);
    renderer.setClearColor(glm::vec4(0.05f, 0.05f, 0.05f, 1.0f));

    auto hudFont = mResourceManager->load<Aello::IFontAsset>("fonts/DejaVuSans.ttf", 20);

    auto breakout = std::make_unique<Aello::BreakoutLayer>(hudFont, width, height, *mResourceManager, *mAudioSystem,
                                                           mAudioSettings);
    Aello::IPausableLayer* breakoutPtr = breakout.get();
    pushLayer(std::move(breakout));

    auto snake =
        std::make_unique<Aello::SnakeLayer>(hudFont, width, height, *mResourceManager, *mAudioSystem, mAudioSettings);
    Aello::IPausableLayer* snakePtr = snake.get();
    pushLayer(std::move(snake));

    // Shared by both the Merchant entity (RpgLayer) and its shop popup, so
    // there's a single source of truth for what's for sale.
    std::vector<Aello::Item> merchantItems = {
        {"Health Potion", 10},
        {"Iron Sword", 50},
        {"Leather Armor", 35},
    };
    Aello::MerchantShopWindow merchantShopWindow(width, height, hudFont, merchantItems);
    Aello::GUI::IWidget* merchantShopPanel = merchantShopWindow.getRoot();

    auto rpg = std::make_unique<Aello::RpgLayer>(hudFont, width, height, *mResourceManager, *mAudioSystem,
                                                 mAudioSettings, merchantItems, merchantShopPanel);
    Aello::IPausableLayer* rpgPtr = rpg.get();
    pushLayer(std::move(rpg));

    std::vector<Aello::SceneManagerLayer::Scene> scenes;
    scenes.push_back({"Menu", {}});
    scenes.push_back({"Breakout", {breakoutPtr}});
    scenes.push_back({"Snake", {snakePtr}});
    scenes.push_back({"RPG", {rpgPtr}});
    auto sceneManagerLayer = std::make_unique<Aello::SceneManagerLayer>(std::move(scenes));
    Aello::SceneManagerLayer& sceneManagerRef = *sceneManagerLayer;
    pushLayer(std::move(sceneManagerLayer));

    auto musicTrack = mResourceManager->load<Aello::IAudioAsset>("audio/ec35748da5ed096f56137908b8d023bd7b502916.mp3");
    mMusic = std::make_unique<Aello::MusicController>(*mAudioSystem, musicTrack, mAudioSettings);

    Aello::SettingsWindow settingsWindow(width, height, hudFont, renderer, mAudioSettings, *mMusic);
    Aello::GUI::IWidget* settingsPanel = settingsWindow.getRoot();

    Aello::MainMenuWindow mainMenu(width, height, hudFont, sceneManagerRef, settingsPanel, *mWindow, *mMusic);
    Aello::GUI::IWidget* mainMenuPanel = mainMenu.getRoot();
    pushLayer(mainMenu.releaseLayer());

    pushLayer(std::make_unique<Aello::PauseMenuLayer>(
        width, height, hudFont, sceneManagerRef, std::vector<Aello::IPausableLayer*>{breakoutPtr, snakePtr, rpgPtr},
        mainMenuPanel, settingsPanel, * mMusic));

    pushLayer(settingsWindow.releaseLayer());
    pushLayer(merchantShopWindow.releaseLayer());

#if AELLO_DEBUG_BUILD
    auto previewLayer = std::make_unique<Aello::GUI::AssetPreviewLayer>(360, 300, *mResourceManager);
    Aello::GUI::AssetPreviewLayer& previewLayerRef = *previewLayer;

    pushLayer(std::move(previewLayer));
    pushLayer(std::make_unique<Aello::GUI::DebugMenuLayer>(*mResourceManager, renderer, previewLayerRef),
              Aello::LayerPurpose::Overlay);
    // ImGuiLayer must render (and get first crack at input) after every other
    // ImGui-drawing layer - see its own doc comment. Also Overlay-purpose, and
    // pushed after DebugMenuLayer above, so pushLayer() places it after it.
    pushLayer(std::make_unique<Aello::GUI::ImGuiLayer>(*mWindow), Aello::LayerPurpose::Overlay);
#endif
}

// Nothing app-specific happens per frame outside the layers themselves -
// Application::run() already calls each active layer's own onUpdate().
void MyApp::onUpdate(float /*deltaTime*/) {}

void MyApp::onShutdown() {}
