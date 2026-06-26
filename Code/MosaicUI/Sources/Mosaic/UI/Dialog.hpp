#pragma once

#include "Mosaic/UI/Common.hpp"

#include <functional>

namespace Mosaic::UI
{
    struct DialogButton
    {
        // Visible label (e.g., "Create Alias")
        String label;
        // Invoked when the button is pressed; return true to close the dialog
        std::function<bool()> onClick;
        // Optional width for uniform sizing; 0 uses text size
        float width = 0.0f;
        // Whether to render this button as the primary action
        bool primary = false;
    };

    // Reusable modal dialog. Usage pattern:
    // 1) Set properties (id, title, message, buttons, etc.)
    // 2) When you want to show: ImGui::openPopup(getPopupTitleId()) and set show=true
    // 3) Call render(show)
    class Dialog
    {
    private:
        String id;             // Unique ID suffix (e.g., "CreateAlias") used in popup identifier
        String title;          // Title text (left-aligned)
        String message;        // Optional body message centered under header
        float width = 480.0f;  // Desired dialog width
        bool centerOnViewport = true;

        // Optional icon texture id shown above message; 0 means none
        ImTextureID iconTexture = 0;
        ImVec2 iconSize = ImVec2(48.0f, 48.0f);

        // Optional content callback to render custom widgets between message and buttons
        std::function<void()> renderContent;

        // Buttons displayed at bottom centered, from left to right
        Vector<DialogButton> buttons;

    public:
        Dialog() = default;

        // Configuration
        Dialog& setId(String const& value)
        {
            id = value;
            return *this;
        }
        Dialog& setTitle(String const& value)
        {
            title = value;
            return *this;
        }
        Dialog& setMessage(String const& value)
        {
            message = value;
            return *this;
        }
        Dialog& setWidth(float value)
        {
            width = value;
            return *this;
        }
        Dialog& setCenterOnViewport(bool value)
        {
            centerOnViewport = value;
            return *this;
        }
        Dialog& setIcon(ImTextureID texture, ImVec2 const& size)
        {
            iconTexture = texture;
            iconSize = size;
            return *this;
        }
        Dialog& setContent(std::function<void()> const& renderer)
        {
            renderContent = renderer;
            return *this;
        }
        Dialog& setButtons(Vector<DialogButton> const& list)
        {
            buttons = list;
            return *this;
        }

        // Returns popup identifier string used with ImGui::OpenPopup
        String getPopupTitleId() const;

        // Renders the modal. Returns true if any button closed the dialog with success semantics
        bool render(bool& show);
    };
}
