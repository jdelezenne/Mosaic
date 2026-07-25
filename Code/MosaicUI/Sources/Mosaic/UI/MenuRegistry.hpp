#pragma once

#include "Mosaic/Commands/CommandArguments.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Core/TypeInfo/TypeInfo.hpp"  // IWYU pragma: keep
#include "Mosaic/Core/Foundation.hpp"

#include <functional>

namespace Mosaic::UI
{
    class MenuRegistry;

    // Alias for dynamic providers used by menu items
    using MenuLabelProvider = std::function<String()>;
    using MenuIconProvider = std::function<String()>;

    /// @brief Builder for adding items to a specific menu without repeating menuId
    class MenuBuilder final
    {
    private:
        MenuRegistry* registry = nullptr;
        String menuId;

        explicit MenuBuilder(MenuRegistry* registry, String menuId)
            : registry(registry)
            , menuId(std::move(menuId))
        {
        }

        friend class MenuRegistry;

    public:
        void addCommandWithId(
            String const& itemId,
            String const& commandId,
            String const& group = "",
            int priority = 0);

        void addCommand(
            String const& commandId,
            String const& group = "",
            int priority = 0);

        void addSubmenu(
            String const& submenuId,
            String const& label,
            String const& icon = "",
            String const& group = "",
            int priority = 0);

        void addSeparator(
            String const& group = "",
            int priority = 0);
    };

    enum class MenuItemType
    {
        Command,
        Submenu,
        Separator,
        Custom
    };

    struct MenuItem final
    {
        MenuItemType type = MenuItemType::Command;
        String id;
        String commandId;                      // For Command type
        Mosaic::CommandArguments commandArgs;  // Optional arguments for command
        String label;                          // Display text
        String icon;                           // Icon for display
        MenuLabelProvider labelProvider;       // Optional dynamic label provider
        MenuIconProvider iconProvider;         // Optional dynamic icon provider
        String group;                          // Logical grouping for separators
        int priority = 0;                      // For ordering within groups

        /// @brief Child menu items for submenus
        Vector<MenuItem> children;

        /// @brief Custom render function for Custom type
        std::function<void()> customRenderer;

        /// @brief Function to check if item should be visible
        std::function<bool()> visibleWhen;

        /// @brief Function to check if item should be enabled
        std::function<bool()> enabledWhen;
    };

    struct Menu final
    {
        String id;
        String title;
        String icon;
        int priority = 0;
        int registrationOrder = 0;
        Vector<MenuItem> items;

        /// @brief Function to check if menu should be visible
        std::function<bool()> visibleWhen;

        /// @brief Whether to sort menu items alphabetically (within group/priority)
        bool sortItemsAlphabetically = false;

        /// @brief Message to show when menu has no visible items (empty = default message)
        String emptyMessage;
    };

    /// @brief Information structure for adding command items to menus
    struct CommandItemInfo final
    {
        MOSAIC_TYPE_INFO(CommandItemInfo)

    public:
        String itemId;
        String commandId;
        String group = "";
        int priority = 0;

        MOSAIC_FIELD(itemId)
        MOSAIC_FIELD(commandId)
        MOSAIC_FIELD(group)
        MOSAIC_FIELD(priority)
    };

    /// @brief Information structure for adding submenus to menus
    struct SubmenuInfo final
    {
        MOSAIC_TYPE_INFO(SubmenuInfo)

    public:
        String submenuId;
        String label;
        String icon = "";
        String group = "";
        int priority = 0;

        MOSAIC_FIELD(submenuId)
        MOSAIC_FIELD(label)
        MOSAIC_FIELD(icon)
        MOSAIC_FIELD(group)
        MOSAIC_FIELD(priority)
    };

    /// @brief Information structure for adding separators to menus
    struct SeparatorInfo final
    {
        MOSAIC_TYPE_INFO(SeparatorInfo)

    public:
        String group = "";
        int priority = 0;

        MOSAIC_FIELD(group)
        MOSAIC_FIELD(priority)
    };

    /// @brief Registry for managing application menus declaratively
    class MenuRegistry final
    {
    private:
        HashMap<String, Menu> menus;
        int nextRegistrationOrder = 0;

    public:
        /// @brief Register a menu with the registry
        void registerMenu(Menu const& menu);

        /// @brief Get a builder scoped to a given menu id
        MenuBuilder forMenu(String const& menuId);

        /// @brief Add a menu item to an existing menu
        void addMenuItem(String const& menuId, MenuItem const& item);

        /// @brief Add a command item to a menu
        void addCommandItem(String const& menuId,
                            String const& itemId,
                            String const& commandId,
                            String const& group = "",
                            int priority = 0);

        /// @brief Add a command item to a menu using commandId as item id (auto-unique within menu)
        void addCommandItem(String const& menuId,
                            String const& commandId,
                            String const& group = "",
                            int priority = 0);

        /// @brief Add a submenu to a menu
        void addSubmenu(String const& menuId,
                        String const& submenuId,
                        String const& label,
                        String const& icon = "",
                        String const& group = "",
                        int priority = 0);

        /// @brief Add a separator to a menu
        void addSeparator(String const& menuId,
                          String const& group = "",
                          int priority = 0);

        /// @brief Add a command item to a menu using struct parameters
        void addCommandItem(String const& menuId, CommandItemInfo const& info);

        /// @brief Add a submenu to a menu using struct parameters
        void addSubmenu(String const& menuId, SubmenuInfo const& info);

        /// @brief Add a separator to a menu using struct parameters
        void addSeparator(String const& menuId, SeparatorInfo const& info);

        /// @brief Remove a menu item
        void removeMenuItem(String const& menuId, String const& itemId);

        /// @brief Remove an entire menu
        void unregisterMenu(String const& menuId);

        /// @brief Get a menu by ID
        Menu const* getMenu(String const& id) const;

        /// @brief Get all registered menus
        Vector<Menu const*> getMenus() const;

        /// @brief Check if a menu exists
        bool hasMenu(String const& id) const;

        /// @brief Clear all menus
        void clear();

    private:
        /// @brief Sort menu items by group, priority, and optionally alphabetically
        void sortMenuItems(Menu& menu);
    };
}
