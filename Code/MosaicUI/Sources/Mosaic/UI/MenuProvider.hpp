#pragma once

#include "Mosaic/Providers/Provider.hpp"
#include "Mosaic/UI/MenuRegistry.hpp"

#include "Mosaic/Core/Foundation.hpp"

namespace Mosaic::UI
{
    /// @brief Information for contributing menu items
    struct MenuItemInfo final
    {
        MOSAIC_TYPE_INFO(MenuItemInfo)

    public:
        MenuItemType type = MenuItemType::Command;
        String id;
        String commandId;
        String label;
        String icon;
        String group;
        Vector<MenuItemInfo> children;
        std::function<void()> customRenderer;
        std::function<bool()> visibleWhen;
        std::function<bool()> enabledWhen;

        MOSAIC_FIELD(type)
        MOSAIC_FIELD(id)
        MOSAIC_FIELD(commandId)
        MOSAIC_FIELD(label)
        MOSAIC_FIELD(icon)
        MOSAIC_FIELD(group)
        MOSAIC_FIELD(children)
        MOSAIC_FIELD(customRenderer)
        MOSAIC_FIELD(visibleWhen)
        MOSAIC_FIELD(enabledWhen)
    };

    /// @brief Information for contributing menus
    struct MenuInfo final
    {
        MOSAIC_TYPE_INFO(MenuInfo)

    public:
        String id;
        String title;
        String icon;
        Vector<MenuItemInfo> items;
        bool sortItemsAlphabetically = false;
        std::function<bool()> visibleWhen;

        MOSAIC_FIELD(id)
        MOSAIC_FIELD(title)
        MOSAIC_FIELD(icon)
        MOSAIC_FIELD(items)
        MOSAIC_FIELD(sortItemsAlphabetically)
        MOSAIC_FIELD(visibleWhen)
    };

    /// @brief Provider that contributes menus to the UI system
    /// Created by extension modules with MenuInfo structures
    class MenuProvider final : public Mosaic::Provider
    {
    private:
        Vector<MenuInfo> menus;

    public:
        /// @brief Create a menu provider with menu definitions
        explicit MenuProvider(Vector<MenuInfo> menus);

        void registerContributions() override;
        void unregisterContributions() override;

    private:
        MenuItem convertToMenuItem(MenuItemInfo const& info) const;
        Menu convertToMenu(MenuInfo const& info) const;
    };
}
