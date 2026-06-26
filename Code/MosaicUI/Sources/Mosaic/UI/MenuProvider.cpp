#include "Mosaic/UI/MenuProvider.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/MenuService.hpp"

namespace Mosaic::UI
{
    MenuProvider::MenuProvider(Vector<MenuInfo> menus)
        : menus(std::move(menus))
    {
    }

    void MenuProvider::registerContributions()
    {
        auto* menuService = MOSAIC_SERVICE(MenuService);
        if (menuService == nullptr)
        {
            MOSAIC_LOG_ERROR("MenuProvider", "MenuService not available for registration");
            return;
        }

        MenuRegistry* registry = menuService->getRegistry();
        if (registry == nullptr)
        {
            MOSAIC_LOG_ERROR("MenuProvider", "MenuRegistry not available for registration");
            return;
        }

        // Register all menus
        for (auto const& menuInfo : menus)
        {
            Menu menu = convertToMenu(menuInfo);
            registry->registerMenu(menu);
            MOSAIC_LOG_DEBUG("MenuProvider", "Registered menu: {}", menu.id);
        }
    }

    void MenuProvider::unregisterContributions()
    {
        auto* menuService = MOSAIC_SERVICE(MenuService);
        if (menuService == nullptr)
        {
            return;
        }

        MenuRegistry* registry = menuService->getRegistry();
        if (registry == nullptr)
        {
            return;
        }

        // Remove all contributed menus
        for (auto const& menuInfo : menus)
        {
            registry->unregisterMenu(menuInfo.id);
            MOSAIC_LOG_DEBUG("MenuProvider", "Unregistered menu: {}", menuInfo.id);
        }
    }

    MenuItem MenuProvider::convertToMenuItem(MenuItemInfo const& info) const
    {
        MenuItem item;
        item.type = info.type;
        item.id = info.id;
        item.commandId = info.commandId;
        item.label = info.label;
        item.icon = info.icon;
        item.group = info.group;
        item.customRenderer = info.customRenderer;
        item.visibleWhen = info.visibleWhen;
        item.enabledWhen = info.enabledWhen;

        // Convert child items recursively
        for (auto const& childInfo : info.children)
        {
            item.children.append(convertToMenuItem(childInfo));
        }

        return item;
    }

    Menu MenuProvider::convertToMenu(MenuInfo const& info) const
    {
        Menu menu;
        menu.id = info.id;
        menu.title = info.title;
        menu.icon = info.icon;
        menu.sortItemsAlphabetically = info.sortItemsAlphabetically;
        menu.visibleWhen = info.visibleWhen;

        // Convert all menu items
        for (auto const& itemInfo : info.items)
        {
            menu.items.append(convertToMenuItem(itemInfo));
        }

        // Ensure IDs are present and unique within this menu
        auto ensureUniqueIds = [&](auto&& self, Vector<MenuItem>& items) -> void
        {
            HashMap<String, int> counts;

            for (auto& item : items)
            {
                if (item.id.isEmpty())
                {
                    if (item.type == MenuItemType::Command && !item.commandId.isEmpty())
                    {
                        String base = item.commandId;
                        int& n = counts[base];
                        if (n == 0)
                        {
                            n = 1;
                            item.id = base;
                        }
                        else
                        {
                            ++n;
                            item.id = base + "." + StringUtilities::toString(n);
                        }
                    }
                    else if (item.type == MenuItemType::Separator)
                    {
                        int& n = counts["separator"];
                        ++n;
                        item.id = "separator_" + StringUtilities::toString(n);
                    }
                    else if (item.type == MenuItemType::Submenu)
                    {
                        String base = !item.label.isEmpty() ? item.label : "submenu";
                        int& n = counts[base];
                        if (n == 0)
                        {
                            n = 1;
                            item.id = base;
                        }
                        else
                        {
                            ++n;
                            item.id = base + "." + StringUtilities::toString(n);
                        }
                    }
                    else
                    {
                        int& n = counts["item"];
                        ++n;
                        item.id = "item." + StringUtilities::toString(n);
                    }
                }
                else
                {
                    counts[item.id] += 1;
                }

                if (item.type == MenuItemType::Submenu)
                {
                    self(self, item.children);
                }
            }
        };

        ensureUniqueIds(ensureUniqueIds, menu.items);

        return menu;
    }
}
