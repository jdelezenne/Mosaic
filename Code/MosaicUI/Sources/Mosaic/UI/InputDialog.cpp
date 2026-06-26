#include "Mosaic/UI/InputDialog.hpp"
#include "Mosaic/UI/ImGui.hpp"

namespace Mosaic::UI
{
    void InputDialog::configure(Config const& configuration)
    {
        cfg = configuration;
        dialog
            .setId(cfg.id)
            .setTitle(cfg.title)
            .setMessage(cfg.message)
            .setWidth(cfg.width)
            .setIcon(cfg.icon, cfg.iconSize)
            .setContent(
                [&]()
                {
                    if (!cfg.label.isEmpty())
                    {
                        ImGui::alignTextToFramePadding();
                        ImGui::text(cfg.label);
                        ImGui::sameLine();
                    }

                    // Input field grows to available width
                    ImGui::PushItemWidth(-1.0f);

                    if (ImGui::IsWindowAppearing())
                    {
                        ImGui::SetKeyboardFocusHere();
                    }

                    ImGui::inputText("##InputDialogText", text, ImGui::InputTextFlags::AutoSelectAll);

                    ImGui::PopItemWidth();
                })
            .setButtons({DialogButton{
                             "Cancel",
                             [&]()
                             {
                                 accepted = false;
                                 return true;
                             },
                             120.0f,
                             false,
                         },
                         DialogButton{
                             cfg.confirmLabel.isEmpty() ? String("OK") : cfg.confirmLabel,
                             [&]()
                             {
                                 accepted = true;
                                 return true;
                             },
                             140.0f,
                             true,
                         }});
    }

    bool InputDialog::render(bool& show)
    {
        accepted = false;
        bool const result = dialog.render(show);
        return result && accepted;
    }

    bool InputDialog::render(bool& show, String& inOutText)
    {
        bool const confirmed = render(show);
        if (confirmed)
        {
            inOutText = text;
        }
        return confirmed;
    }
}
