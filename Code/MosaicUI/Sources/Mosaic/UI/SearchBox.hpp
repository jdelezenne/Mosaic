#pragma once

#include "Mosaic/Core/Foundation.hpp"

#include <functional>

namespace Mosaic::UI
{
    /// A Blender-style search box widget with embedded search and clear icons
    class SearchBox final
    {
    public:
        SearchBox();
        ~SearchBox() = default;

        // Callback type invoked when the user presses Enter while the search box is focused
        using OnEnterCallback = std::function<void()>;  // Callback executed on Enter key press

        /// Renders the search box and returns true if the search text changed
        /// @param label Unique label for the widget (use ## prefix for hidden labels)
        /// @param searchQuery Reference to search text
        /// @param placeholder Placeholder text to show when empty (default: "Search...")
        /// @param width Width of the search box (-1.0f for auto-width, default: -1.0f)
        /// @param onEnter Optional callback executed when Enter is pressed while focused
        /// @return True if the search text changed this frame
        bool render(
            StringView label,
            String& searchQuery,
            StringView placeholder = "Search...",
            float width = -1.0f,
            OnEnterCallback onEnter = nullptr);

        /// Sets whether the search box should be focused on the next render
        void setFocusRequested(bool focus = true);

        /// Returns true if the search box is currently focused
        bool isFocused() const;

        /// Clears the search text and optionally focuses the input
        void clear(char* buffer, bool focus = true);

        /// Clears the search text and optionally focuses the input (String version)
        void clear(String& searchQuery, bool focus = true);

        /// Sets whether text should be automatically selected when the search box gains focus
        void setAutoSelectOnFocus(bool autoSelect = true);

        /// Returns true if text will be automatically selected when the search box gains focus
        bool getAutoSelectOnFocus() const;

    private:
        bool shouldFocusSearch = false;
        bool autoSelectOnFocus = true;

        void drawSearchIcon(float centerX, float centerY, float size, unsigned int color);
        void drawClearIcon(float centerX, float centerY, float size, unsigned int color);
    };
}
