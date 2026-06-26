#include "Mosaic/UI/MenuService.hpp"

#include "Mosaic/Commands/CommandService.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/UI/ImGui.hpp"
#include "Mosaic/UI/KeybindingService.hpp"

namespace Mosaic::UI
{
    MenuService::MenuService(CommandService* service, KeybindingService* keybindingService)
        : registry(std::make_unique<MenuRegistry>())
    {
        commandService = service;
        this->keybindingService = keybindingService;
    }

    MenuService::~MenuService() = default;

    void MenuService::setSettingsService(SettingsService* service)
    {
        settingsService = service;
    }

    bool MenuService::getHoverToOpenEnabled() const
    {
        if (settingsService == nullptr)
        {
            return false;
        }
        return settingsService->get<bool>("ui/menuHoverToOpen");
    }

    int MenuService::getHoverDelay() const
    {
        if (settingsService == nullptr)
        {
            return 300; // Default 300ms
        }
        return settingsService->get<int>("ui/menuHoverDelay");
    }

    MenuRegistry* MenuService::getRegistry() const
    {
        return registry.get();
    }

    void MenuService::renderMenuBar()
    {
        if (!ImGui::beginMainMenuBar())
        {
            return;
        }

        renderMenus();

        ImGui::endMainMenuBar();
    }

    void MenuService::renderMenus()
    {
        auto menus = registry->getMenus();
        for (auto const* menu : menus)
        {
            if (!menu)
            {
                continue;
            }

            // Check if menu should be visible
            if (menu->visibleWhen && !menu->visibleWhen())
            {
                continue;
            }

            if (renderMenu(menu->id))
            {
                String emptyMessage = menu->emptyMessage.isEmpty() ? "No items available" : menu->emptyMessage;
                renderMenuItems(menu->items, emptyMessage);
                ImGui::endMenu();
            }
        }
    }

    bool MenuService::renderMenu(String const& menuId)
    {
        auto const* menu = registry->getMenu(menuId);

        if (!menu)
        {
            return false;
        }

        // Check if menu should be visible
        if (menu->visibleWhen && !menu->visibleWhen())
        {
            return false;
        }

        String displayTitle = menu->title;
        if (!menu->icon.isEmpty())
        {
            displayTitle = menu->icon + " " + displayTitle;
        }

        // Always use ImGui's standard menu behavior - this is crucial for proper functionality
        bool menuOpened = ImGui::beginMenu(displayTitle);

        // Add hover-to-open functionality as a layer on top (when enabled)
        if (getHoverToOpenEnabled() && !menuOpened)
        {
            // Check if we're hovering over the menu button
            if (ImGui::isItemHovered())
            {
                updateHoverState(menuId);

                // If we've been hovering long enough, programmatically open the menu
                if (shouldOpenOnHover(menuId))
                {
                    resetHoverState();

                    // Force the menu to open by setting internal ImGui state
                    ImGui::openPopup(displayTitle);
                    // Try the menu again now that it should be open
                    menuOpened = ImGui::beginMenu(displayTitle);
                }
            }
            else if (hoveredMenuId == menuId)
            {
                // Mouse left this menu, reset hover state
                resetHoverState();
            }
        }

        return menuOpened;
    }

    void MenuService::renderMenuItems(Vector<MenuItem> const& items, String const& emptyMessage)
    {
        String lastGroup;
        bool hasVisibleItems = false;

        // First pass: check if any items are visible
        for (auto const& item : items)
        {
            if (isMenuItemVisible(item))
            {
                hasVisibleItems = true;
                break;
            }
        }

        // If no items are visible, show a disabled placeholder
        if (!hasVisibleItems)
        {
            ImGui::menuItem(emptyMessage, "", false, false);
            return;
        }

        // Reorder: render grouped items first (preserving group order), then ungrouped items as their own trailing group
        struct GroupBucket
        {
            String id;
            Vector<MenuItem const*> entries;
        };

        Vector<GroupBucket> groups;
        Vector<MenuItem const*> ungrouped;

        // Partition items while preserving first-seen group order
        for (auto const& item : items)
        {
            if (!isMenuItemVisible(item))
            {
                continue;
            }

            if (item.group.isEmpty())
            {
                ungrouped.append(&item);
                continue;
            }

            bool found = false;

            for (auto& bucket : groups)
            {
                if (bucket.id == item.group)
                {
                    bucket.entries.append(&item);
                    found = true;
                    break;
                }
            }

            if (!found)
            {
                GroupBucket b;
                b.id = item.group;
                b.entries.append(&item);
                groups.append(std::move(b));
            }
        }

        bool firstRendered = false;

        // Render grouped items with separators between different groups
        for (auto const& bucket : groups)
        {
            if (firstRendered)
            {
                ImGui::separator();
            }
            for (MenuItem const* it : bucket.entries)
            {
                if (it == nullptr)
                {
                    continue;
                }
                // Avoid leading separators
                if (it->type == MenuItemType::Separator && !firstRendered)
                {
                    continue;
                }
                renderMenuItem(*it);
                firstRendered = true;
            }
        }

        // Render ungrouped items as a trailing group if any
        if (!ungrouped.isEmpty())
        {
            if (firstRendered)
            {
                ImGui::separator();
            }
            for (MenuItem const* it : ungrouped)
            {
                if (it == nullptr)
                {
                    continue;
                }
                // Avoid leading separators when nothing rendered yet
                if (it->type == MenuItemType::Separator && !firstRendered)
                {
                    continue;
                }
                renderMenuItem(*it);
                firstRendered = true;
            }
        }
    }

    void MenuService::renderMenuItem(MenuItem const& item)
    {
        if (!isMenuItemVisible(item))
        {
            return;
        }

        switch (item.type)
        {
            case MenuItemType::Command:
            {
                String label = getMenuItemLabel(item);
                String shortcut = "";
                if (keybindingService && !item.commandId.isEmpty())
                {
                    shortcut = keybindingService->getBindingLabel(item.commandId);
                }
                bool enabled = isMenuItemEnabled(item);
                bool selected = false;

                if (ImGui::menuItem(label, shortcut, selected, enabled))
                {
                    handleMenuItemActivation(item);
                }
                break;
            }

            case MenuItemType::Submenu:
            {
                // Hide submenu entirely if none of its children are visible
                bool anyChildVisible = false;
                for (auto const& child : item.children)
                {
                    if (isMenuItemVisible(child))
                    {
                        anyChildVisible = true;
                        break;
                    }
                }
                if (!anyChildVisible)
                {
                    break;
                }

                String label = getMenuItemLabel(item);
                if (ImGui::beginMenu(label, isMenuItemEnabled(item)))
                {
                    renderMenuItems(item.children);
                    ImGui::endMenu();
                }
                break;
            }

            case MenuItemType::Separator:
            {
                ImGui::separator();
                break;
            }

            case MenuItemType::Custom:
            {
                if (item.customRenderer)
                {
                    item.customRenderer();
                }
                break;
            }
        }
    }

    MenuItem MenuService::createCommandItem(
        String const& itemId,
        String const& commandId,
        String const& group,
        Mosaic::CommandArguments args) const
    {
        MenuItem item;
        item.type = MenuItemType::Command;
        item.id = itemId;
        item.commandId = commandId;
        item.group = group;
        item.commandArgs = std::move(args);

        return item;
    }

    MenuItem MenuService::createCommandItem(
        String const& commandId,
        String const& group,
        Mosaic::CommandArguments args) const
    {
        return createCommandItem(commandId, commandId, group, std::move(args));
    }

    MenuItem MenuService::createSubmenuFromCommands(
        String const& submenuId,
        String const& label,
        Vector<std::pair<String, Mosaic::CommandArguments>> const& commands,
        String const& icon,
        String const& group,
        int priority) const
    {
        MenuItem submenu;
        submenu.type = MenuItemType::Submenu;
        submenu.id = submenuId;
        submenu.label = label;
        submenu.icon = icon;
        submenu.group = group;
        submenu.priority = priority;

        int idx = 0;
        for (auto const& [cmdId, cmdArgs] : commands)
        {
            String childId = submenuId + "." + StringUtilities::toString(idx++);
            submenu.children.append(createCommandItem(childId, cmdId, "", cmdArgs));
        }

        return submenu;
    }

    bool MenuService::isMenuItemVisible(MenuItem const& item) const
    {
        // Check custom visibility function
        if (item.visibleWhen && !item.visibleWhen())
        {
            return false;
        }

        // For command items, check command visibility
        if (item.type == MenuItemType::Command && commandService && !item.commandId.isEmpty())
        {
            return commandService->isCommandVisible(item.commandId);
        }

        return true;
    }

    bool MenuService::isMenuItemEnabled(MenuItem const& item) const
    {
        // Check custom enabled function
        if (item.enabledWhen && !item.enabledWhen())
        {
            return false;
        }

        // For command items, check if command can be executed
        if (item.type == MenuItemType::Command && commandService && !item.commandId.isEmpty())
        {
            return commandService->canExecuteCommand(item.commandId);
        }

        return true;
    }

    String MenuService::getMenuItemLabel(MenuItem const& item) const
    {
        String label;

        // Prefer dynamic providers when available
        if (item.labelProvider)
        {
            String dynamicLabel = item.labelProvider();
            String iconText = item.iconProvider ? item.iconProvider() : item.icon;

            if (!dynamicLabel.isEmpty())
            {
                label = dynamicLabel;
                if (!iconText.isEmpty())
                {
                    label = iconText + " " + label;
                }
            }
            // If provider returned empty, fall through to static/command-based logic
        }

        if (label.isEmpty() && !item.label.isEmpty())
        {
            // Use explicit label if provided
            label = item.label;
            String iconText;
            if (item.iconProvider)
            {
                iconText = item.iconProvider();
            }
            else
            {
                iconText = item.icon;
            }

            if (!iconText.isEmpty())
            {
                label = iconText + " " + label;
            }
        }

        if (label.isEmpty() && item.type == MenuItemType::Command && commandService && !item.commandId.isEmpty())
        {
            // For command items, get label from command service
            label = commandService->getCommandDisplayTitle(item.commandId);
        }

        if (label.isEmpty())
        {
            label = item.id;
        }

        return label;
    }

    void MenuService::handleMenuItemActivation(MenuItem const& item)
    {
        if (item.type == MenuItemType::Command && commandService && !item.commandId.isEmpty())
        {
            if (!item.commandArgs.isEmpty())
            {
                commandService->executeCommand(item.commandId, item.commandArgs);
            }
            else
            {
                commandService->executeCommand(item.commandId);
            }
        }
    }

    bool MenuService::shouldOpenOnHover(String const& menuId) const
    {
        if (!getHoverToOpenEnabled() || hoveredMenuId != menuId || !hasHoverStartTime)
        {
            return false;
        }

        auto now = std::chrono::steady_clock::now();
        auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(now - hoverStartTime).count();
        return elapsedMs >= getHoverDelay();
    }

    void MenuService::updateHoverState(String const& menuId)
    {
        if (hoveredMenuId != menuId)
        {
            hoveredMenuId = menuId;
            hoverStartTime = std::chrono::steady_clock::now();
            hasHoverStartTime = true;
        }
    }

    void MenuService::resetHoverState()
    {
        hoveredMenuId.removeAll();
        hasHoverStartTime = false;
    }
}
