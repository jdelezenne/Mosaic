#include "FilterDropdownButton.hpp"

#include "Mosaic/UI/ImGui.hpp"

namespace Mosaic
{
    FilterDropdownButton::FilterDropdownButton()
        : buttonScreenPos{}
        , buttonSize{}
    {
    }

    bool FilterDropdownButton::render(
        char const* popupId,
        char const* buttonText,
        ItemsProviderFunc itemsProvider,
        FilterStateFunc filterState,
        FilterChangeFunc onFilterChange,
        ActionFunc onAction,
        float maxHeight,
        float width)
    {
        if (!itemsProvider || !filterState || !onFilterChange || !onAction)
        {
            return false;
        }

        bool filterChanged = false;

        // Capture button position before rendering
        buttonScreenPos = ImGui::GetCursorScreenPos();

        // Render the main button
        bool buttonClicked = ImGui::button(buttonText);

        // Capture button size after rendering
        buttonSize = ImGui::GetItemRectSize();

        // Open popup when button clicked
        if (buttonClicked)
        {
            ImGui::openPopup(popupId);
        }

        // Set up dropdown positioning if popup is about to open
        if (ImGui::isPopupOpen(popupId))
        {
            positionDropdown();
        }

        // Render dropdown content
        if (ImGui::beginPopup(popupId, ImGui::WindowFlags::NoTitleBar | ImGui::WindowFlags::NoResize | ImGui::WindowFlags::NoSavedSettings | ImGui::WindowFlags::NoMove))
        {
            Vector<String> items = itemsProvider();

            if (items.isEmpty())
            {
                ImGui::textDisabled("No items found");
            }
            else
            {
                // Calculate height for scrollable region
                float scrollHeight = maxHeight;
                if (scrollHeight <= 0.0f)
                {
                    // Auto-calculate height: 25% of screen height
                    scrollHeight = ImGui::GetIO().DisplaySize.y * 0.25f;
                }

                // Set popup width
                float popupWidth = width > 0.0f ? width : 200.0f;

                // Render scrollable filter items
                if (ImGui::beginChild(
                        "FilterScrollRegion",
                        ImVec2(popupWidth, scrollHeight),
                        ImGui::ChildFlags::None,
                        ImGui::WindowFlags::AlwaysVerticalScrollbar))
                {
                    renderFilterItems(items, filterState, onFilterChange, filterChanged);
                }
                ImGui::endChild();

                renderActionButtons(items, onAction, filterChanged);
            }

            ImGui::endPopup();
        }

        return filterChanged;
    }

    void FilterDropdownButton::renderFilterItems(
        Vector<String> const& items,
        FilterStateFunc filterState,
        FilterChangeFunc onFilterChange,
        bool& filterChanged)
    {
        for (auto const& item : items)
        {
            bool enabled = filterState(item);
            if (ImGui::checkbox(item, &enabled))
            {
                auto const& io = ImGui::GetIO();
                bool const exclusiveMode = io.KeyCtrl || io.KeySuper;  // Command on macOS, Ctrl elsewhere

                if (exclusiveMode)
                {
                    // Exclusive mode: disable all others and enable only this one
                    for (auto const& otherItem : items)
                    {
                        onFilterChange(otherItem, otherItem == item);
                    }
                }
                else
                {
                    // Normal mode: toggle this item only
                    onFilterChange(item, enabled);
                }
                filterChanged = true;
            }
        }
    }

    void FilterDropdownButton::renderActionButtons(
        Vector<String> const& items,
        ActionFunc onAction,
        bool& filterChanged)
    {
        float const buttonWidth = 60.0f;
        float const buttonHeight = 24.0f;
        ImVec2 const buttonSize(buttonWidth, buttonHeight);

        // Center the buttons
        float totalButtonWidth = (buttonWidth * 3) + (ImGui::getStyle().ItemSpacing.x * 2);
        float contentWidth = ImGui::getContentSize().x;
        float buttonStartX = (contentWidth - totalButtonWidth) * 0.5f;

        if (buttonStartX > 0.0f)
        {
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + buttonStartX);
        }

        // All button
        if (ImGui::button("All", buttonSize))
        {
            onAction("all", items);
            filterChanged = true;
        }

        ImGui::sameLine();

        // None button
        if (ImGui::button("None", buttonSize))
        {
            onAction("none", items);
            filterChanged = true;
        }

        ImGui::sameLine();

        // Invert button
        if (ImGui::button("Invert", buttonSize))
        {
            onAction("invert", items);
            filterChanged = true;
        }
    }

    void FilterDropdownButton::closeDropdown()
    {
        ImGui::CloseCurrentPopup();
    }

    void FilterDropdownButton::openDropdown(char const* popupId)
    {
        ImGui::openPopup(popupId);
    }

    bool FilterDropdownButton::isDropdownOpen(char const* popupId) const
    {
        return ImGui::isPopupOpen(popupId);
    }

    void FilterDropdownButton::positionDropdown() const
    {
        // Position at bottom-left of button
        ImVec2 dropdownPos = buttonScreenPos;
        dropdownPos.y += buttonSize.y;
        ImGui::setNextWindowPos(dropdownPos);

        // Set minimum width to match button width
        ImGui::setNextWindowSizeConstraints(ImVec2(buttonSize.x, 0), ImVec2(FLT_MAX, FLT_MAX));
    }
}
