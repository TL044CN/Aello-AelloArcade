/**
 * @file MerchantShopWindow.hpp
 * @author Shodan
 * @brief A small centered popup listing a merchant's buyable items
 * @version 0.1
 * @date 2026-08-14
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include "Components.hpp"

#include <Aello/Resource/IFontAsset.hpp>

#include <Aello_GUI/Containers/PanelBuilder.hpp>
#include <Aello_GUI/Controls/Label.hpp>
#include <Aello_GUI/Core/PopupWindow.hpp>

#include <glm/glm.hpp>

#include <cstdint>
#include <format>
#include <memory>
#include <vector>

namespace Aello {

/// @brief Builds a whole Aello::GUI::GUILayer via GUI::PopupWindow whose one
///        Panel - centered, hidden until opened - lists a merchant's items,
///        one Label each. Modeled directly on SettingsWindow.hpp's shape.
/// @details No purchase/currency logic - there is no inventory/gold system
///          anywhere in this codebase to hook a transaction into; this is
///          display-only for v1, toggled by RpgLayer's own activate
///          interaction (see RpgLayer::onKeyboard()).
class MerchantShopWindow : public GUI::PopupWindow {
public:
    /// @brief Construct the shop popup and its GUILayer
    /// @param width The main window's width, in pixels
    /// @param height The main window's height, in pixels
    /// @param font Font for this popup's own widget labels - must outlive this
    ///             window
    /// @param items The items to list - built once, statically, at construction
    MerchantShopWindow(uint32_t width, uint32_t height, std::shared_ptr<IFontAsset> font,
                       const std::vector<Item>& items)
        : PopupWindow(width, height, std::move(font)) {
        constexpr glm::vec2 kPanelSize(260.0f, 320.0f);
        glm::vec2 panelPos((static_cast<float>(width) - kPanelSize.x) * 0.5f,
                           (static_cast<float>(height) - kPanelSize.y) * 0.5f);

        GUI::PanelBuilder builder(mFont);
        builder.rect(GUI::Rect{panelPos, kPanelSize}).vertical(8.0f).label("Merchant");

        for (const Item& item : items) {
            builder.add(std::make_unique<GUI::Label>(mFont, std::format("{} — {}g", item.name, item.price)), 0.0f,
                        6.0f);
        }

        setRoot(builder.closeButton("Close").build());
        mRoot->setVisible(false);
    }
};

} // namespace Aello
