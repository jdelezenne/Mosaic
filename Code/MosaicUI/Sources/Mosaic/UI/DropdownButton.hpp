#pragma once

#include "Mosaic/UI/Common.hpp"

#include <functional>

namespace Mosaic::UI
{
    /// A reusable dropdown button widget that combines a customizable button with a dropdown popup
    /// The button and dropdown content are fully customizable through function callbacks
    /// Provides automatic positioning and sizing for consistent behavior
    class DropdownButton final
    {
    public:
        /// Function type for rendering the main button content
        /// Should return true if the button was clicked (triggering dropdown)
        using ButtonRenderFunc = std::function<bool()>;

        /// Function type for rendering the dropdown content
        /// Called when the dropdown is open
        using DropdownRenderFunc = std::function<void()>;

        DropdownButton();
        ~DropdownButton() = default;

        /// Renders the dropdown button and popup
        /// @param popupId Unique identifier for the popup (used internally by ImGui)
        /// @param buttonRenderer Function to render the button content
        /// @param dropdownRenderer Function to render the dropdown content
        /// @return True if the dropdown state changed this frame
        bool render(
            const char* popupId,
            ButtonRenderFunc buttonRenderer,
            DropdownRenderFunc dropdownRenderer);

        bool renderToggleSplit(
            const char* popupId,
            bool* toggled,
            const char* label,
            DropdownRenderFunc dropdownRenderer,
            const char* arrowTooltip = nullptr,
            const char* mainTooltip = nullptr);

        /// Forces the dropdown to close
        void closeDropdown();

        /// Forces the dropdown to open
        void openDropdown(const char* popupId);

        /// Returns true if the dropdown is currently open
        bool isDropdownOpen(const char* popupId) const;

    private:
        // Position tracking for dropdown alignment
        ImVec2 buttonScreenPos{};
        ImVec2 buttonSize{};

        void positionDropdown() const;
    };
}
