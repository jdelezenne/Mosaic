#pragma once

#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/UI/Dialog.hpp"

namespace Mosaic::UI
{
    // Simple text input modal built on top of Dialog.
    // Usage:
    //   InputDialog dlg;
    //   dlg.configure({
    //       .id = "RenameBranch",
    //       .title = "Rename Branch",
    //       .message = "This branch is tracking origin/master and renaming this branch will not change the branch name on the remote.",
    //       .label = "Name",
    //       .confirmLabel = "Rename",
    //       .icon = iconId // optional
    //   });
    //   dlg.setInitialText(name);
    //   if (show) { ImGui::openPopup(dlg.getPopupTitleId()); }
    //   if (dlg.render(show)) name = dlg.getText();
    class InputDialog
    {
    public:
        struct Config
        {
            String id;
            String title;
            String message;     // Optional
            String label = "";  // Field label (left of input)
            String confirmLabel = "OK";
            ImTextureID icon = 0;  // Optional
            ImVec2 iconSize = ImVec2(48.0f, 48.0f);
            float width = 520.0f;
        };

    private:
        Dialog dialog;
        Config cfg;
        String text;
        bool accepted = false;

    public:
        InputDialog() = default;

        void configure(Config const& configuration);
        void setInitialText(String const& value)
        {
            text = value;
        }
        String const& getText() const
        {
            return text;
        }
        String getPopupTitleId() const
        {
            return dialog.getPopupTitleId();
        }

        // Renders the modal. Returns true if user confirmed (accepted) this frame
        bool render(bool& show);
        // Convenience overload: updates the provided string on confirm
        bool render(bool& show, String& inOutText);
    };
}
