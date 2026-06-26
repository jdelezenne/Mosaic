#include "Mosaic/UI/DropdownSearchBox.hpp"

#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/UI/SearchBox.hpp"

#include <algorithm>

namespace Mosaic::UI
{
    DropdownSearchBox::DropdownSearchBox()
        : selectedIndex(0)
        , showDropdown(false)
        , focusRequested(false)
        , wasSearchBoxFocused(false)
    {
    }

    bool DropdownSearchBox::render(const char* label, String& selectedItem, ItemProviderFunc itemProvider, const char* placeholder, float width, OnEnterCallback onEnter)
    {
        if (!itemProvider)
        {
            return false;
        }

        bool itemChanged = false;
        String originalItem = selectedItem;

        // Create UI::SearchBox for the input field
        static UI::SearchBox searchBox;
        if (focusRequested)
        {
            searchBox.setFocusRequested(true);
            focusRequested = false;
        }

        // Render the search box
        String searchText = selectedItem;
        bool searchChanged = searchBox.render(
            label, searchText, placeholder, width, [onEnter, &selectedItem, &searchText]()
            {
                // Sync current input text into selectedItem before firing callback
                selectedItem = searchText;
                if (onEnter)
                {
                    onEnter(selectedItem);
                }
            });
        if (searchChanged)
        {
            selectedItem = searchText;
            itemChanged = true;
        }

        // Track search box position and focus state
        searchBoxPos = ImGui::GetItemRectMin();
        bool currentlyFocused = searchBox.isFocused();
        bool searchBoxWasFocused = wasSearchBoxFocused;
        wasSearchBoxFocused = currentlyFocused;

        // Get filtered items
        Vector<String> filteredItems = itemProvider(selectedItem);

        // Same line for the dropdown button
        ImGui::sameLine(0, 0);

        // Render dropdown arrow button
        if (ImGui::arrowButton((String(label) + "_dropdown"), ImGui::Dir::Down))
        {
            showDropdown = true;
            selectedIndex = 0;  // Reset selection to first item
        }
        else if ((searchBoxWasFocused || searchChanged) && !filteredItems.isEmpty() && !selectedItem.isEmpty())
        {
            // Show dropdown when focused OR when text changed (typing detected), but only if there's search text
            showDropdown = true;
            selectedIndex = 0;  // Reset selection to first item
        }
        else if (searchChanged && selectedItem.isEmpty())
        {
            // Hide dropdown when search text is cleared
            showDropdown = false;
        }

        // Render dropdown window if needed
        if (showDropdown)
        {
            renderDropdownWindow(filteredItems, selectedItem, onEnter);
            if (selectedItem != originalItem)
            {
                itemChanged = true;
            }
        }
        else
        {
            // If dropdown is closed but Enter is pressed while the searchbox is focused, fire onEnter with current text
            if (onEnter && wasSearchBoxFocused && (ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter)))
            {
                selectedItem = searchText;
                onEnter(selectedItem);
            }
        }

        return itemChanged;
    }

    void DropdownSearchBox::renderDropdownWindow(const Vector<String>& items, String& selectedItem, OnEnterCallback onEnter)
    {
        if (items.isEmpty())
        {
            showDropdown = false;
            return;
        }

        // Calculate window dimensions
        float maxTextWidth = 0.0f;
        for (const auto& item : items)
        {
            String displayName = StringUtilities::toDisplayName(item);
            float textWidth = ImGui::measureText(displayName).x;
            maxTextWidth = std::max(maxTextWidth, textWidth);
        }

        // Add padding and ensure minimum/maximum width
        const float padding = ImGui::getStyle().ItemSpacing.x * 2.0f + ImGui::getStyle().FramePadding.x * 2.0f;
        const float minWidth = 140.0f;
        const float maxWidth = 300.0f;
        float windowWidth = std::clamp(maxTextWidth + padding, minWidth, maxWidth);

        ImVec2 buttonPos = ImGui::GetItemRectMin();
        ImVec2 windowPos = ImVec2(searchBoxPos.x, buttonPos.y + ImGui::GetFrameHeight());
        ImGui::setNextWindowPos(windowPos);
        ImGui::setNextWindowSize(ImVec2(windowWidth, 0));

        // Window flags to prevent focus stealing (like CommandPalette)
        ImGui::WindowFlags windowFlags = ImGui::WindowFlags::NoTitleBar |
                                         ImGui::WindowFlags::NoResize |
                                         ImGui::WindowFlags::NoMove |
                                         ImGui::WindowFlags::NoSavedSettings |
                                         ImGui::WindowFlags::NoDocking |
                                         ImGui::WindowFlags::NoScrollbar |
                                         ImGui::WindowFlags::NoFocusOnAppearing |
                                         ImGui::WindowFlags::NoNavFocus;

        if (ImGui::begin("DropdownSearchBoxWindow", nullptr, windowFlags))
        {
            updateKeyboardNavigation(items, selectedItem, onEnter);

            // Check focus state
            bool windowFocused = ImGui::isWindowFocused(ImGui::FocusedFlags::RootAndChildWindows);
            bool windowHovered = ImGui::isWindowHovered(ImGui::HoveredFlags::RootAndChildWindows);

            // Render items
            for (int i = 0; i < static_cast<int>(items.getCount()); ++i)
            {
                const auto& item = items[i];
                String displayName = StringUtilities::toDisplayName(item);
                bool const selected = (i == selectedIndex);

                if (ImGui::selectable(displayName, selected))
                {
                    selectedItem = item;
                    showDropdown = false;
                    setFocusRequested(true);

                    if (onEnter)
                    {
                        onEnter(selectedItem);
                    }
                }

                // Update selection on mouse hover
                if (ImGui::isItemHovered())
                {
                    selectedIndex = i;
                }
            }

            // Close dropdown if neither searchbox nor window is focused/hovered
            if (!wasSearchBoxFocused && !windowFocused && !windowHovered)
            {
                // Also check for mouse clicks outside
                if (ImGui::isMouseClicked(ImGui::MouseButton::Left))
                {
                    showDropdown = false;
                }
            }
        }
        ImGui::end();
    }

    void DropdownSearchBox::updateKeyboardNavigation(const Vector<String>& items, String& selectedItem, OnEnterCallback onEnter)
    {
        if (items.isEmpty())
        {
            return;
        }

        // Handle keyboard navigation
        if (ImGui::IsKeyPressed(ImGuiKey_Escape))
        {
            showDropdown = false;
        }
        else if (ImGui::IsKeyPressed(ImGuiKey_UpArrow))
        {
            selectedIndex = std::max(0, selectedIndex - 1);
        }
        else if (ImGui::IsKeyPressed(ImGuiKey_DownArrow))
        {
            selectedIndex = std::min(static_cast<int>(items.getCount()) - 1, selectedIndex + 1);
        }
        else if (ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter))
        {
            if (selectedIndex >= 0 && selectedIndex < static_cast<int>(items.getCount()))
            {
                selectedItem = items[selectedIndex];
                showDropdown = false;
                setFocusRequested(true);
                if (onEnter)
                {
                    onEnter(selectedItem);
                }
            }
            else if (onEnter)
            {
                onEnter(selectedItem);
            }
        }

        // Ensure selected index is within bounds
        if (selectedIndex >= static_cast<int>(items.getCount()))
        {
            selectedIndex = std::max(0, static_cast<int>(items.getCount()) - 1);
        }
    }

    void DropdownSearchBox::setFocusRequested(bool focus)
    {
        focusRequested = focus;
    }

    bool DropdownSearchBox::isFocused() const
    {
        return wasSearchBoxFocused;
    }

    void DropdownSearchBox::clear(String& selectedItem, bool focus)
    {
        selectedItem.removeAll();
        showDropdown = false;
        selectedIndex = 0;
        if (focus)
        {
            setFocusRequested(true);
        }
    }

    void DropdownSearchBox::closeDropdown()
    {
        showDropdown = false;
    }

    void DropdownSearchBox::openDropdown()
    {
        showDropdown = true;
        selectedIndex = 0;
    }

    bool DropdownSearchBox::isDropdownOpen() const
    {
        return showDropdown;
    }
}
