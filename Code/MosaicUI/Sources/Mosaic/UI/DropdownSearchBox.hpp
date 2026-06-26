#pragma once

#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/UI/ImGui.hpp"

#include <functional>

namespace Mosaic::UI
{
    /// A generic searchable dropdown widget that combines a search box with an autocomplete dropdown
    /// Provides keyboard navigation (up/down arrows, enter, escape) and mouse interaction
    /// Can be used for any type of searchable data: categories, files, users, commands, etc.
    class DropdownSearchBox final
    {
    public:
        /// Function type for providing filtered items based on search text
        /// Parameters: searchText -> vector of matching items
        using ItemProviderFunc = std::function<Vector<String>(String const&)>;

        /// Callback type invoked when Enter is pressed. Receives the current text/selection
        using OnEnterCallback = std::function<void(String const&)>; // Executed on Enter with current value

        DropdownSearchBox();
        ~DropdownSearchBox() = default;

        /// Renders the searchable dropdown and returns true if the selected item changed
        /// @param label Unique label for the widget (use ## prefix for hidden labels)
        /// @param selectedItem Reference to string that will hold the selected item
        /// @param itemProvider Function that provides filtered items based on search text
        /// @param placeholder Placeholder text to show when empty (default: "Search...")
        /// @param width Width of the dropdown (-1.0f for auto-width, default: 140.0f)
        /// @param onEnter Optional callback executed when Enter is pressed
        /// @return True if the selected item changed this frame
        bool render(const char* label, String& selectedItem, ItemProviderFunc itemProvider, const char* placeholder = "Search...", float width = 140.0f, OnEnterCallback onEnter = nullptr);

        /// Sets whether the search box should be focused on the next render
        void setFocusRequested(bool focus = true);

        /// Returns true if the search box is currently focused
        bool isFocused() const;

        /// Clears the selected item and optionally focuses the input
        void clear(String& selectedItem, bool focus = true);

        /// Forces the dropdown to close
        void closeDropdown();

        /// Forces the dropdown to open with all items
        void openDropdown();

        /// Returns true if the dropdown is currently open
        bool isDropdownOpen() const;

    private:
        int selectedIndex = 0;
        bool showDropdown = false;
        bool focusRequested = false;
        bool wasSearchBoxFocused = false;

        // For position tracking
        ImVec2 searchBoxPos;

        void renderDropdownWindow(const Vector<String>& items, String& selectedItem, OnEnterCallback onEnter);
        void updateKeyboardNavigation(const Vector<String>& items, String& selectedItem, OnEnterCallback onEnter);
    };
}
