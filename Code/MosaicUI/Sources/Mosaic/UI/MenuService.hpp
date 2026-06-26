#pragma once

#include "Mosaic/Commands/CommandArguments.hpp"
#include "Mosaic/Commands/CommandService.hpp"
#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/UI/MenuRegistry.hpp"

#include <chrono>

namespace Mosaic
{
    class SettingsService;
}

namespace Mosaic::UI
{
    class KeybindingService;

    /// @brief Service for rendering and managing application menus
    class MenuService final
    {
    private:
        CommandService* commandService = nullptr;
        KeybindingService* keybindingService = nullptr;
        SettingsService* settingsService = nullptr;

        std::unique_ptr<MenuRegistry> registry;

        // Hover-to-open functionality
        String hoveredMenuId;
        std::chrono::steady_clock::time_point hoverStartTime;
        bool hasHoverStartTime = false;

    public:
        MenuService(CommandService* service, KeybindingService* keybindingService = nullptr);
        ~MenuService();

        /// @brief Set the settings service for menu behavior configuration
        void setSettingsService(SettingsService* service);

        /// @brief Get hover-to-open setting
        bool getHoverToOpenEnabled() const;

        /// @brief Get hover delay setting in milliseconds
        int getHoverDelay() const;

        /// @brief Get the menu registry
        MenuRegistry* getRegistry() const;

        /// @brief Render a menu bar with all registered menus
        void renderMenuBar();

        /// @brief Render menus within an existing menu bar context
        void renderMenus();

        /// @brief Render a specific menu by ID
        bool renderMenu(String const& menuId);

        /// @brief Render menu items for a menu
        void renderMenuItems(Vector<MenuItem> const& items, String const& emptyMessage = "");

        /// @brief Render a single menu item
        void renderMenuItem(MenuItem const& item);

        /// @brief Create a menu item bound to a command, auto-populating label/icon and deferring visibility/enabled to CommandService
        MenuItem createCommandItem(String const& itemId,
                                   String const& commandId,
                                   String const& group = "",
                                   Mosaic::CommandArguments args = {}) const;

        /// @brief Create a command menu item using the commandId as the item id
        MenuItem createCommandItem(String const& commandId,
                                   String const& group = "",
                                   Mosaic::CommandArguments args = {}) const;

        /// @brief Create a submenu from a list of command IDs with optional arguments
        MenuItem createSubmenuFromCommands(String const& submenuId,
                                           String const& label,
                                           Vector<std::pair<String, Mosaic::CommandArguments>> const& commands,
                                           String const& icon = "",
                                           String const& group = "",
                                           int priority = 0) const;

    private:
        /// @brief Check if menu item should be visible
        bool isMenuItemVisible(MenuItem const& item) const;

        /// @brief Check if menu item should be enabled
        bool isMenuItemEnabled(MenuItem const& item) const;

        /// @brief Get display label for a menu item
        String getMenuItemLabel(MenuItem const& item) const;

        /// @brief Handle menu item activation
        void handleMenuItemActivation(MenuItem const& item);

        /// @brief Check if menu should open based on hover state
        bool shouldOpenOnHover(String const& menuId) const;

        /// @brief Update hover state for a menu
        void updateHoverState(String const& menuId);

        /// @brief Reset hover state
        void resetHoverState();
    };
}
