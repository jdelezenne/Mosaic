#include "Mosaic/UI/MenuRegistry.hpp"

#include "Mosaic/Core/StringUtilities.hpp"

#include <algorithm>

namespace Mosaic::UI
{
    MOSAIC_ENUM_TYPE(MenuItemType)
    MOSAIC_ENUM_VALUE(MenuItemType, Command)
    MOSAIC_ENUM_VALUE(MenuItemType, Submenu)
    MOSAIC_ENUM_VALUE(MenuItemType, Separator)
    MOSAIC_ENUM_VALUE(MenuItemType, Custom)

    MenuBuilder MenuRegistry::forMenu(String const& menuId)
    {
        return MenuBuilder(this, menuId);
    }
    void MenuRegistry::registerMenu(Menu const& menu)
    {
        Menu menuCopy = menu;
        menuCopy.registrationOrder = nextRegistrationOrder++;
        menus[menu.id] = menuCopy;

        // Sort the items after registration
        auto iter = menus.find(menu.id);
        if (iter != menus.end())
        {
            sortMenuItems(iter->second);
        }
    }

    void MenuRegistry::addMenuItem(String const& menuId, MenuItem const& item)
    {
        auto iter = menus.find(menuId);
        if (iter != menus.end())
        {
            iter->second.items.append(item);
            sortMenuItems(iter->second);
        }
    }

    void MenuRegistry::addCommandItem(
        String const& menuId,
        String const& itemId,
        String const& commandId,
        String const& group,
        int priority)
    {
        MenuItem item;
        item.type = MenuItemType::Command;
        item.id = itemId;
        item.commandId = commandId;
        item.group = group;
        item.priority = priority;

        addMenuItem(menuId, item);
    }

    void MenuRegistry::addCommandItem(
        String const& menuId,
        String const& commandId,
        String const& group,
        int priority)
    {
        String uniqueId = commandId;

        auto iter = menus.find(menuId);
        if (iter != menus.end())
        {
            auto const& items = iter->second.items;
            auto isTaken = [&items](String const& id)
            {
                return std::any_of(items.begin(), items.end(), [&id](MenuItem const& x)
                                   {
                                       return x.id == id;
                                   });
            };

            if (isTaken(uniqueId))
            {
                int idx = 2;
                while (isTaken(commandId + "." + StringUtilities::toString(idx)))
                {
                    ++idx;
                }
                uniqueId = commandId + "." + StringUtilities::toString(idx);
            }
        }

        addCommandItem(menuId, uniqueId, commandId, group, priority);
    }

    void MenuRegistry::addSubmenu(
        String const& menuId,
        String const& submenuId,
        String const& label,
        String const& icon,
        String const& group,
        int priority)
    {
        MenuItem item;
        item.type = MenuItemType::Submenu;
        item.id = submenuId;
        item.label = label;
        item.icon = icon;
        item.group = group;
        item.priority = priority;

        addMenuItem(menuId, item);
    }

    void MenuRegistry::addSeparator(
        String const& menuId,
        String const& group,
        int priority)
    {
        MenuItem item;
        item.type = MenuItemType::Separator;
        item.id = "separator_" + StringUtilities::toString(priority);
        item.group = group;
        item.priority = priority;

        addMenuItem(menuId, item);
    }

    void MenuRegistry::removeMenuItem(
        String const& menuId, String const& itemId)
    {
        auto iter = menus.find(menuId);
        if (iter != menus.end())
        {
            auto& items = iter->second.items;
            items.removeRange(
                std::remove_if(items.begin(), items.end(), [&itemId](MenuItem const& item)
                               {
                                   return item.id == itemId;
                               }),
                items.end());
        }
    }

    void MenuRegistry::unregisterMenu(String const& menuId)
    {
        menus.remove(menuId);
    }

    Menu const* MenuRegistry::getMenu(String const& id) const
    {
        auto iter = menus.find(id);
        return (iter != menus.end()) ? &iter->second : nullptr;
    }

    Vector<Menu const*> MenuRegistry::getMenus() const
    {
        Vector<Menu const*> result;
        result.reserve(menus.getCount());

        for (auto const& [id, menu] : menus)
        {
            result.append(&menu);
        }

        // Sort by priority, then by registration order (preserves insertion order)
        std::sort(result.begin(), result.end(), [](Menu const* a, Menu const* b)
                  {
                      if (a->priority != b->priority)
                      {
                          return a->priority < b->priority;
                      }
                      return a->registrationOrder < b->registrationOrder;
                  });

        return result;
    }

    bool MenuRegistry::hasMenu(String const& id) const
    {
        return menus.find(id) != menus.end();
    }

    void MenuRegistry::clear()
    {
        menus.removeAll();
    }

    void MenuRegistry::sortMenuItems(Menu& menu)
    {
        auto& items = menu.items;

        // Sort by group first (empty groups last), then by priority within group, optionally alphabetically
        std::stable_sort(
            items.begin(), items.end(), [alphabetical = menu.sortItemsAlphabetically](MenuItem const& a, MenuItem const& b)
            {
                if (a.group != b.group)
                {
                    bool aEmpty = a.group.isEmpty();
                    bool bEmpty = b.group.isEmpty();

                    if (aEmpty != bEmpty)
                    {
                        return !aEmpty; // non-empty groups come before empty group
                    }

                    return a.group < b.group;
                }

                if (a.priority != b.priority)
                {
                    return a.priority < b.priority;
                }

                // If alphabetical sorting is enabled and priorities are equal, sort by label
                if (alphabetical)
                {
                    String aTitle = a.label;

                    if (aTitle.isEmpty() && a.labelProvider)
                    {
                        aTitle = a.labelProvider();
                    }

                    String bTitle = b.label;

                    if (bTitle.isEmpty() && b.labelProvider)
                    {
                        bTitle = b.labelProvider();
                    }

                    if (!aTitle.isEmpty() && !bTitle.isEmpty())
                    {
                        aTitle = StringUtilities::toLower(aTitle);
                        bTitle = StringUtilities::toLower(bTitle);
                        return aTitle < bTitle;
                    }
                }

                return false; // Keep original order if not alphabetical or no labels
            });
    }

    void MenuRegistry::addCommandItem(String const& menuId, CommandItemInfo const& info)
    {
        MenuItem item;
        item.type = MenuItemType::Command;
        item.id = info.itemId;
        item.commandId = info.commandId;
        item.group = info.group;
        item.priority = info.priority;

        addMenuItem(menuId, item);
    }

    void MenuRegistry::addSubmenu(String const& menuId, SubmenuInfo const& info)
    {
        MenuItem item;
        item.type = MenuItemType::Submenu;
        item.id = info.submenuId;
        item.label = info.label;
        item.icon = info.icon;
        item.group = info.group;
        item.priority = info.priority;

        addMenuItem(menuId, item);
    }

    void MenuRegistry::addSeparator(String const& menuId, SeparatorInfo const& info)
    {
        MenuItem item;
        item.type = MenuItemType::Separator;
        item.id = "separator_" + StringUtilities::toString(info.priority);
        item.group = info.group;
        item.priority = info.priority;

        addMenuItem(menuId, item);
    }
}

namespace Mosaic::UI
{
    void MenuBuilder::addCommandWithId(String const& itemId,
                                       String const& commandId,
                                       String const& group,
                                       int priority)
    {
        if (registry)
        {
            registry->addCommandItem(menuId, itemId, commandId, group, priority);
        }
    }

    void MenuBuilder::addCommand(String const& commandId,
                                 String const& group,
                                 int priority)
    {
        if (registry)
        {
            registry->addCommandItem(menuId, commandId, group, priority);
        }
    }

    void MenuBuilder::addSubmenu(String const& submenuId,
                                 String const& label,
                                 String const& icon,
                                 String const& group,
                                 int priority)
    {
        if (registry)
        {
            registry->addSubmenu(menuId, submenuId, label, icon, group, priority);
        }
    }

    void MenuBuilder::addSeparator(String const& group,
                                   int priority)
    {
        if (registry)
        {
            registry->addSeparator(menuId, group, priority);
        }
    }
}
