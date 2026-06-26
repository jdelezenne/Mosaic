#include "Mosaic/UI/QuitConfirmationDialog.hpp"

#include "Mosaic/UI/Common.hpp"
#include "Mosaic/UI/Utilities.hpp"

namespace Mosaic::UI
{
    QuitConfirmationDialog::QuitConfirmationDialog()
    {
    }

    QuitConfirmationDialog::~QuitConfirmationDialog()
    {
    }

    bool QuitConfirmationDialog::render(bool& showDialog, ImageCache* imageCache)
    {
        bool userConfirmed = false;
        float constexpr DialogWidth = 420.0f;

        // Center the dialog in the main window
        ImGuiViewport const* viewport = ImGui::GetMainViewport();
        ImVec2 center = ImVec2(viewport->Pos.x + viewport->Size.x * 0.5f, viewport->Pos.y + viewport->Size.y * 0.5f);
        ImGui::setNextWindowPos(center, ImGui::Cond::Always, ImVec2(0.5f, 0.5f));
        ImGui::setNextWindowSize(ImVec2(DialogWidth, 0), ImGui::Cond::Always);  // 0 height = auto-size

        // Borderless dialog appearance
        ImGui::pushStyleVar(ImGui::StyleVar::WindowPadding, ImVec2(20, 16));
        ImGui::pushStyleVar(ImGui::StyleVar::WindowRounding, 12.0f);
        ImGui::pushStyleVar(ImGui::StyleVar::FrameRounding, 8.0f);
        ImGui::pushStyleVar(ImGui::StyleVar::ItemSpacing, ImVec2(8, 8));

        // Dark theme colors
        ImGui::pushStyleColor(ImGui::Color::PopupBg, ImVec4(0.16f, 0.16f, 0.16f, 0.95f));
        ImGui::pushStyleColor(ImGui::Color::Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
        ImGui::pushStyleColor(ImGui::Color::Separator, ImVec4(0.4f, 0.4f, 0.4f, 1.0f));

        ImGui::WindowFlags const flags = ImGui::WindowFlags::NoCollapse |
                                         ImGui::WindowFlags::NoResize |
                                         ImGui::WindowFlags::NoDocking |
                                         ImGui::WindowFlags::NoScrollbar |
                                         ImGui::WindowFlags::NoScrollWithMouse |
                                         ImGui::WindowFlags::NoTitleBar |
                                         ImGui::WindowFlags::Modal;

        bool wasShowing = showDialog;
        if (ImGui::beginPopupModal("Confirm Exit##QuitConfirmation", &showDialog, flags))
        {
            float const contentWidth = ImGui::getContentSize().x;

            // App icon
            float const iconSize = 48.0f;

            if (imageCache != nullptr)
            {
                CachedImage const* appIcon = imageCache->getImage("Images/App.png");
                if (appIcon != nullptr && appIcon->isLoaded)
                {
                    // Center the icon horizontally
                    float const iconX = (contentWidth - iconSize) * 0.5f;
                    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + iconX);
                    ImGui::Image(reinterpret_cast<void*>(static_cast<intptr_t>(appIcon->textureId)), ImVec2(iconSize, iconSize));
                }
            }

            ImGui::spacing();

            // Center the text
            const char* text = "Are you sure you want to exit Mosaic?";
            float const textWidth = ImGui::measureText(text).x;
            float const textX = (contentWidth - textWidth) * 0.5f;
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + textX);
            ImGui::text(text);

            ImGui::spacing();

            ImGui::separator();

            ImGui::spacing();

            const char* checkboxText = "Don't show this confirmation again";
            float const checkboxWidth = ImGui::measureText(checkboxText).x + ImGui::GetFrameHeight() + ImGui::getStyle().ItemSpacing.x;
            float const checkboxX = (contentWidth - checkboxWidth) * 0.5f;
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + checkboxX);
            ImGui::checkbox(checkboxText, &dontShowAgain);

            ImGui::spacing();

            float constexpr ButtonWidth = 120.0f;
            float constexpr ButtonHeight = 28.0f;
            float constexpr ButtonSpacing = 12.0f;
            float const totalButtonWidth = (ButtonWidth * 2) + ButtonSpacing;
            float const buttonStartX = (contentWidth - totalButtonWidth) * 0.5f;

            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + buttonStartX);

            ImGui::pushStyleColor(ImGui::Color::Button, ImVec4(0.35f, 0.35f, 0.35f, 1.0f));
            ImGui::pushStyleColor(ImGui::Color::ButtonHovered, ImVec4(0.4f, 0.4f, 0.4f, 1.0f));
            ImGui::pushStyleColor(ImGui::Color::ButtonActive, ImVec4(0.3f, 0.3f, 0.3f, 1.0f));
            ImGui::pushStyleColor(ImGui::Color::Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));

            if (ImGui::button("Cancel", ImVec2(ButtonWidth, ButtonHeight)))
            {
                dontShowAgain = false;
                showDialog = false;
            }

            ImGui::popStyleColor(4);

            ImGui::sameLine(0, ButtonSpacing);

            ImGui::pushStyleColor(ImGui::Color::Button, ImVec4(0.0f, 0.5f, 1.0f, 1.0f));
            ImGui::pushStyleColor(ImGui::Color::ButtonHovered, ImVec4(0.2f, 0.6f, 1.0f, 1.0f));
            ImGui::pushStyleColor(ImGui::Color::ButtonActive, ImVec4(0.0f, 0.45f, 0.95f, 1.0f));
            ImGui::pushStyleColor(ImGui::Color::Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));

            if (ImGui::button("Quit", ImVec2(ButtonWidth, ButtonHeight)) || ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter))
            {
                userConfirmed = true;
                showDialog = false;
            }

            ImGui::popStyleColor(4);

            if (ImGui::IsKeyPressed(ImGuiKey_Escape))
            {
                dontShowAgain = false;
                showDialog = false;
            }

            ImGui::endPopup();
        }
        else if (wasShowing && !showDialog)
        {
            dontShowAgain = false;
        }

        ImGui::popStyleColor(3);
        ImGui::popStyleVar(4);

        return userConfirmed;
    }
}
