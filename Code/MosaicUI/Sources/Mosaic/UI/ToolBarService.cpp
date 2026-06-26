#include "Mosaic/UI/ToolBarService.hpp"

#include "Mosaic/Commands/CommandService.hpp"
#include "Mosaic/UI/Utilities.hpp"

namespace Mosaic::UI
{
    ToolBarService::ToolBarService(CommandService* service)
        : registry(std::make_unique<ToolBarRegistry>())
    {
        commandService = service;
    }

    ToolBarService::~ToolBarService() = default;

    ToolBarRegistry* ToolBarService::getRegistry() const
    {
        return registry.get();
    }

    float ToolBarService::renderToolBarsInArea(String const& area, ImVec2 const& position, float availableWidth)
    {
        auto toolbars = registry->getToolBarsInArea(area);
        float totalHeight = 0.0f;

        ImVec2 currentPos = position;

        for (auto const* toolbar : toolbars)
        {
            if (!toolbar || !toolbar->visible)
            {
                continue;
            }

            // Check if toolbar should be visible
            if (toolbar->visibleWhen && !toolbar->visibleWhen())
            {
                continue;
            }

            float height = renderToolBar(toolbar->id, currentPos, availableWidth);
            currentPos.y += height;
            totalHeight += height;
        }

        return totalHeight;
    }

    float ToolBarService::renderToolBar(String const& toolbarId, ImVec2 const& position, float availableWidth)
    {
        auto const* toolbar = registry->getToolBar(toolbarId);
        if (!toolbar || !toolbar->visible)
        {
            return 0.0f;
        }

        // Check if toolbar should be visible
        if (toolbar->visibleWhen && !toolbar->visibleWhen())
        {
            return 0.0f;
        }

        ImGui::setNextWindowPos(position);
        ImGui::setNextWindowSize(ImVec2(availableWidth, 0));

        ImGui::WindowFlags const flags = ImGui::WindowFlags::NoDecoration |
                                         ImGui::WindowFlags::NoMove |
                                         ImGui::WindowFlags::NoResize |
                                         ImGui::WindowFlags::NoSavedSettings |
                                         ImGui::WindowFlags::NoScrollbar;

        ImGui::pushStyleVar(ImGui::StyleVar::WindowRounding, 0.0f);
        ImGui::pushStyleVar(ImGui::StyleVar::WindowPadding, ImVec2(8.0f, 6.0f));

        bool windowOpen = ImGui::begin("##ToolBar_" + toolbarId, nullptr, flags);
        float height = 0.0f;

        if (windowOpen)
        {
            renderToolBarItems(toolbar->items);
            height = ImGui::GetWindowHeight();
        }

        ImGui::end();
        ImGui::popStyleVar(2);

        return height;
    }

    void ToolBarService::renderToolBarItems(Vector<ToolBarItem> const& items)
    {
        // Vertically center toolbar items by adjusting frame padding to fill the content height
        ImGuiStyle const& style = ImGui::getStyle();
        float const windowHeight = ImGui::GetWindowSize().y;
        float const contentHeight = windowHeight - style.WindowPadding.y * 2.0f;
        float const fontSize = ImGui::GetFontSize();
        float const padY = contentHeight > fontSize ? (contentHeight - fontSize) * 0.5f : style.FramePadding.y;
        ImGui::pushStyleVar(ImGui::StyleVar::FramePadding, ImVec2(style.FramePadding.x, padY));

        String lastGroup;
        bool needsSeparator = false;

        for (auto const& item : items)
        {
            if (!isToolBarItemVisible(item))
            {
                continue;
            }

            // Add separator between different groups
            if (!item.group.isEmpty() && !lastGroup.isEmpty() && item.group != lastGroup)
            {
                needsSeparator = true;
            }

            if (needsSeparator && item.type != ToolBarItemType::Separator)
            {
                ImGui::separatorVertical();
                ImGui::sameLine();
                needsSeparator = false;
            }

            renderToolBarItem(item);
            lastGroup = item.group;
        }

        ImGui::popStyleVar();
    }

    void ToolBarService::renderToolBarItem(ToolBarItem const& item)
    {
        if (!isToolBarItemVisible(item))
        {
            return;
        }

        ImGuiStyle const& style = ImGui::getStyle();
        float const contentHeight = ImGui::GetWindowSize().y - style.WindowPadding.y * 2.0f;

        switch (item.type)
        {
            case ToolBarItemType::Command:
            {
                String icon = getToolBarItemIcon(item);
                String label = getToolBarItemLabel(item);
                String tooltip = getToolBarItemTooltip(item);
                bool enabled = isToolBarItemEnabled(item);

                bool clicked = false;
                withToolBarButton(
                    [&]()
                    {
                        ImGui::beginDisabled(!enabled);

                        bool const hasIcon = !icon.isEmpty();
                        if (hasIcon)
                        {
                            ImGuiStyle const& s = ImGui::getStyle();
                            float const padX = s.FramePadding.x;
                            float const padY = std::max(0.0f, s.FramePadding.y - 1.0f);
                            ImGui::pushStyleVar(ImGui::StyleVar::FramePadding, ImVec2(padX, padY));
                        }

                        if (item.size == ToolBarItemSize::Small)
                        {
                            clicked = ImGui::button(icon.isEmpty() ? label : icon, ImVec2(0.0f, contentHeight));
                        }
                        else if (item.size == ToolBarItemSize::Medium)
                        {
                            // Constrain to single-line button in main toolbar height
                            clicked = ImGui::button(icon.isEmpty() ? label : icon, ImVec2(0.0f, contentHeight));
                        }
                        else  // ToolBarItemSize::Large
                        {
                            // Icon with text side-by-side
                            if (!icon.isEmpty() && !label.isEmpty())
                            {
                                String combined = icon + " " + label;
                                clicked = ImGui::button(combined, ImVec2(0.0f, contentHeight));
                            }
                            else
                            {
                                clicked = ImGui::button(icon.isEmpty() ? label : icon, ImVec2(0.0f, contentHeight));
                            }
                        }

                        if (hasIcon)
                        {
                            ImGui::popStyleVar();
                        }

                        ImGui::endDisabled();
                    },
                    enabled);

                if (clicked && enabled)
                {
                    handleToolBarItemActivation(item);
                }

                if (ImGui::isItemHovered() && !tooltip.isEmpty())
                {
                    ImGui::setTooltip(tooltip);
                }

                ImGui::sameLine();
                break;
            }

            case ToolBarItemType::Separator:
            {
                ImGui::separatorVertical();
                ImGui::sameLine();
                break;
            }

            case ToolBarItemType::Spacer:
            {
                // Add flexible space
                ImGui::dummy(ImVec2(ImGui::getContentSize().x, 1.0f));
                break;
            }

            case ToolBarItemType::Custom:
            {
                if (item.customRenderer)
                {
                    item.customRenderer();
                    ImGui::sameLine();
                }
                break;
            }
        }
    }

    bool ToolBarService::isToolBarItemVisible(ToolBarItem const& item) const
    {
        // Check custom visibility function
        if (item.visibleWhen && !item.visibleWhen())
        {
            return false;
        }

        // For command items, check command visibility
        if (item.type == ToolBarItemType::Command && commandService && !item.commandId.isEmpty())
        {
            return commandService->isCommandVisible(item.commandId);
        }

        return true;
    }

    bool ToolBarService::isToolBarItemEnabled(ToolBarItem const& item) const
    {
        // Check custom enabled function
        if (item.enabledWhen && !item.enabledWhen())
        {
            return false;
        }

        // For command items, check if command can be executed
        if (item.type == ToolBarItemType::Command && commandService && !item.commandId.isEmpty())
        {
            return commandService->canExecuteCommand(item.commandId);
        }

        return true;
    }

    String ToolBarService::getToolBarItemLabel(ToolBarItem const& item) const
    {
        String label;

        if (!item.label.isEmpty())
        {
            label = item.label;
        }
        else if (item.type == ToolBarItemType::Command && commandService && !item.commandId.isEmpty())
        {
            // For command items, get label from command service
            label = commandService->getCommandTitle(item.commandId);
        }

        return label;
    }

    String ToolBarService::getToolBarItemIcon(ToolBarItem const& item) const
    {
        String icon;

        if (!item.icon.isEmpty())
        {
            icon = item.icon;
        }
        else if (item.type == ToolBarItemType::Command && commandService && !item.commandId.isEmpty())
        {
            // For command items, get icon from command service
            icon = commandService->getCommandIcon(item.commandId);
        }

        return icon;
    }

    String ToolBarService::getToolBarItemTooltip(ToolBarItem const& item) const
    {
        String tooltip;

        if (!item.tooltip.isEmpty())
        {
            tooltip = item.tooltip;
        }
        else if (item.type == ToolBarItemType::Command && commandService && !item.commandId.isEmpty())
        {
            // For command items, use command title as tooltip
            tooltip = commandService->getCommandTitle(item.commandId);
            // TODO: Add keybinding shortcut to tooltip
        }

        return tooltip;
    }

    void ToolBarService::handleToolBarItemActivation(ToolBarItem const& item)
    {
        if (item.type == ToolBarItemType::Command && commandService && !item.commandId.isEmpty())
        {
            commandService->executeCommand(item.commandId);
        }
    }

    ImVec2 ToolBarService::calculateButtonSize(ToolBarItem const& item) const
    {
        switch (item.size)
        {
            case ToolBarItemSize::Small:
                return ImVec2(24.0f, 24.0f);

            case ToolBarItemSize::Medium:
                return ImVec2(48.0f, 48.0f);

            case ToolBarItemSize::Large:
                return ImVec2(80.0f, 32.0f);
        }

        return ImVec2(24.0f, 24.0f);
    }
}
