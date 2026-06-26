#pragma once

#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/UI/ImGui.hpp"

#include <functional>

namespace Mosaic
{
    /// @brief A reusable filter dropdown button widget with checkboxes and action buttons
    ///
    /// This widget provides a dropdown with checkable items and built-in All/None/Invert actions.
    /// It supports hotkey exclusive selection (Command/Ctrl+click) and is designed to be reusable
    /// across different views for filtering functionality.
    class FilterDropdownButton
    {
    public:
        /// @brief Function type for getting all available items to filter
        /// @return Vector of all available items for filtering
        using ItemsProviderFunc = std::function<Vector<String>()>;

        /// @brief Function type for getting current filter state
        /// @param item The item name
        /// @return True if the item is currently enabled/filtered
        using FilterStateFunc = std::function<bool(String const& item)>;

        /// @brief Function type called when filter state changes
        /// @param item The item name
        /// @param enabled The new state (true = enabled/show, false = disabled/hide)
        using FilterChangeFunc = std::function<void(String const& item, bool enabled)>;

        /// @brief Function type called when All/None/Invert actions are triggered
        /// @param action The action type: "all", "none", or "invert"
        /// @param items All available items that the action applies to
        using ActionFunc = std::function<void(String const& action, Vector<String> const& items)>;

        FilterDropdownButton();
        ~FilterDropdownButton() = default;

        /// @brief Renders the filter dropdown button
        /// @param popupId Unique identifier for the popup
        /// @param buttonText Text to show on the button
        /// @param itemsProvider Function to get all available items
        /// @param filterState Function to check if an item is currently enabled
        /// @param onFilterChange Function called when a filter changes
        /// @param onAction Function called for All/None/Invert actions
        /// @param maxHeight Maximum height for the scrollable area (0 = auto)
        /// @param width Width of the dropdown popup (0 = auto)
        /// @return True if any filter state changed this frame
        bool render(
            char const* popupId,
            char const* buttonText,
            ItemsProviderFunc itemsProvider,
            FilterStateFunc filterState,
            FilterChangeFunc onFilterChange,
            ActionFunc onAction,
            float maxHeight = 0.0f,
            float width = 200.0f);

        /// @brief Forces the dropdown to close
        void closeDropdown();

        /// @brief Forces the dropdown to open
        void openDropdown(char const* popupId);

        /// @brief Returns true if the dropdown is currently open
        bool isDropdownOpen(char const* popupId) const;

    private:
        void renderFilterItems(
            Vector<String> const& items,
            FilterStateFunc filterState,
            FilterChangeFunc onFilterChange,
            bool& filterChanged);

        void renderActionButtons(
            Vector<String> const& items,
            ActionFunc onAction,
            bool& filterChanged);

        // Position tracking for dropdown alignment
        ImVec2 buttonScreenPos{};
        ImVec2 buttonSize{};

        void positionDropdown() const;
    };
}
