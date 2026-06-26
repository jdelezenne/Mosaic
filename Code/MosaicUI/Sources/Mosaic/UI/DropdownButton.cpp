#include "Mosaic/UI/DropdownButton.hpp"

#include "Mosaic/UI/ImGui.hpp"
#include "Mosaic/UI/SplitButton.hpp"

namespace Mosaic::UI
{
    DropdownButton::DropdownButton()
        : buttonScreenPos{}
        , buttonSize{}
    {
    }

    bool DropdownButton::render(
        const char* popupId,
        ButtonRenderFunc buttonRenderer,
        DropdownRenderFunc dropdownRenderer)
    {
        if (!buttonRenderer || !dropdownRenderer)
        {
            return false;
        }

        bool stateChanged = false;

        // Capture button position before rendering
        buttonScreenPos = ImGui::GetCursorScreenPos();

        bool buttonClicked = buttonRenderer();

        // Capture button size after rendering
        buttonSize = ImGui::GetItemRectSize();

        // Handle button click based on mode
        if (buttonClicked)
        {
            ImGui::openPopup(popupId);
            stateChanged = true;
        }

        // Set up dropdown positioning if popup is about to open
        if (ImGui::isPopupOpen(popupId))
        {
            positionDropdown();
        }

        // Render dropdown content
        ImGui::WindowFlags popupFlags = ImGui::WindowFlags::None;
        // Match filter dropdown style: no title bar, no resizing, no saved settings; border style handled by theme
        popupFlags |= ImGui::WindowFlags::NoTitleBar | ImGui::WindowFlags::NoResize | ImGui::WindowFlags::NoSavedSettings | ImGui::WindowFlags::NoMove;
        if (ImGui::beginPopup(popupId, popupFlags))
        {
            // Ensure the popup content region starts nicely aligned
            ImGui::PushItemWidth(ImMax(buttonSize.x, 200.0f));
            dropdownRenderer();
            ImGui::PopItemWidth();
            ImGui::endPopup();
        }

        return stateChanged;
    }

    bool DropdownButton::renderToggleSplit(
        const char* popupId,
        bool* toggled,
        const char* label,
        DropdownRenderFunc dropdownRenderer,
        const char* arrowTooltip,
        const char* mainTooltip)
    {
        if (toggled == nullptr || dropdownRenderer == nullptr)
        {
            return false;
        }

        UI::SplitButtonResult const res = UI::renderSplitButton(label, *toggled, arrowTooltip, mainTooltip);

        bool changed = false;
        if (res.mainClicked)
        {
            *toggled = !*toggled;
            changed = true;
        }

        if (res.arrowClicked)
        {
            ImGui::openPopup(popupId);
            changed = true;
        }

        // Match original dropdown positioning logic: capture rect and delegate to positionDropdown()
        buttonScreenPos = ImGui::GetItemRectMin();
        buttonSize = ImGui::GetItemRectSize();
        if (ImGui::isPopupOpen(popupId))
        {
            positionDropdown();
        }

        ImGui::WindowFlags popupFlags = ImGui::WindowFlags::NoTitleBar |
                                        ImGui::WindowFlags::NoResize |
                                        ImGui::WindowFlags::NoSavedSettings |
                                        ImGui::WindowFlags::NoMove;

        if (ImGui::beginPopup(popupId, popupFlags))
        {
            ImGui::PushItemWidth(ImMax(ImGui::measureText(label).x + ImGui::getStyle().FramePadding.x * 2.0f, 200.0f));

            dropdownRenderer();

            ImGui::PopItemWidth();
            ImGui::endPopup();
        }

        return changed;
    }

    void DropdownButton::closeDropdown()
    {
        ImGui::CloseCurrentPopup();
    }

    void DropdownButton::openDropdown(const char* popupId)
    {
        ImGui::openPopup(popupId);
    }

    bool DropdownButton::isDropdownOpen(const char* popupId) const
    {
        return ImGui::isPopupOpen(popupId);
    }

    void DropdownButton::positionDropdown() const
    {
        // Default position: bottom-left of the button
        ImVec2 pos = buttonScreenPos;
        pos.y += buttonSize.y;

        // If popup would overflow to the right, align to bottom-right of the button instead
        ImGuiViewport const* vp = ImGui::GetMainViewport();
        float const viewportRight = vp->WorkPos.x + vp->WorkSize.x;

        // Heuristic expected width: at least button width, otherwise a reasonable default
        float const expectedWidth = buttonSize.x > 0.0f ? ImMax(buttonSize.x, 320.0f) : 320.0f;
        bool const wouldOverflowRight = (pos.x + expectedWidth) > viewportRight;

        ImVec2 pivot(0.0f, 0.0f);
        if (wouldOverflowRight)
        {
            // Anchor the popup's top-right corner to the button's right edge
            pos.x = buttonScreenPos.x + buttonSize.x;
            pivot.x = 1.0f;
        }

        ImGui::setNextWindowPos(pos, ImGui::Cond::Appearing, pivot);
        ImGui::setNextWindowSizeConstraints(ImVec2(buttonSize.x, 0), ImVec2(FLT_MAX, FLT_MAX));
    }
}
