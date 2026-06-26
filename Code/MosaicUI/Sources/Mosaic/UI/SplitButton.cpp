#include "Mosaic/UI/SplitButton.hpp"
#include "Mosaic/UI/Common.hpp"

namespace Mosaic::UI
{
    SplitButtonResult renderSplitButton(
        StringView label,
        StringView arrowTooltip,
        StringView mainTooltip)
    {
        return renderCustomSplitButton(
            [label]()
            {
                ImGui::text(label);
            },
            arrowTooltip,
            mainTooltip);
    }

    SplitButtonResult renderSplitButton(
        StringView label,
        bool isOn,
        StringView arrowTooltip,
        StringView mainTooltip)
    {
        return renderCustomSplitButtonWithWidth(
            [label]()
            {
                ImGui::text(label);
            },
            ImGui::measureText(label).x,
            isOn,
            arrowTooltip,
            mainTooltip);
    }

    SplitButtonResult renderSplitButtonWithWidth(
        StringView label,
        float mainContentWidth,
        bool isOn,
        StringView arrowTooltip,
        StringView mainTooltip)
    {
        SplitButtonResult result;

        ImDrawList* drawList = ImGui::GetWindowDrawList();
        ImGuiStyle& style = ImGui::getStyle();

        const float arrowWidth = ImGui::GetFrameHeight();
        const float totalHeight = ImGui::GetFrameHeight();
        const float minMainWidth = style.FramePadding.x * 2.0f + mainContentWidth;

        const ImVec2 cursorPos = ImGui::GetCursorScreenPos();
        const float mainWidth = ImMax(minMainWidth, 0.0f);

        const ImVec2 totalSize(mainWidth + arrowWidth, totalHeight);

        const ImRect mainRect(cursorPos, ImVec2(cursorPos.x + mainWidth, cursorPos.y + totalHeight));
        const ImRect arrowRect(ImVec2(cursorPos.x + mainWidth, cursorPos.y),
                               ImVec2(cursorPos.x + totalSize.x, cursorPos.y + totalHeight));
        const ImRect totalRect(cursorPos, ImVec2(cursorPos.x + totalSize.x, cursorPos.y + totalHeight));

        const bool mainHovered = ImGui::isMouseHoveringRect(mainRect.Min, mainRect.Max);
        const bool arrowHovered = ImGui::isMouseHoveringRect(arrowRect.Min, arrowRect.Max);

        const bool mainClicked = mainHovered && ImGui::isMouseClicked(ImGui::MouseButton::Left);
        const bool arrowClicked = arrowHovered && ImGui::isMouseClicked(ImGui::MouseButton::Left);

        ImU32 mainColor, arrowColor, borderColor, textColor;

        if (mainClicked)
        {
            mainColor = ImGui::getColorU32(ImGui::Color::ButtonActive);
            arrowColor = ImGui::getColorU32(ImGui::Color::Button);
        }
        else if (arrowClicked)
        {
            mainColor = ImGui::getColorU32(ImGui::Color::Button);
            arrowColor = ImGui::getColorU32(ImGui::Color::ButtonActive);
        }
        else if (mainHovered)
        {
            mainColor = isOn ? ImGui::getColorU32(ImGui::Color::ButtonActive) : ImGui::getColorU32(ImGui::Color::ButtonHovered);
            arrowColor = ImGui::getColorU32(ImGui::Color::Button);
        }
        else if (arrowHovered)
        {
            mainColor = ImGui::getColorU32(ImGui::Color::Button);
            arrowColor = ImGui::getColorU32(ImGui::Color::ButtonHovered);
        }
        else
        {
            mainColor = isOn ? ImGui::getColorU32(ImGui::Color::ButtonActive) : ImGui::getColorU32(ImGui::Color::Button);
            arrowColor = ImGui::getColorU32(ImGui::Color::Button);
        }

        borderColor = ImGui::getColorU32(ImGui::Color::Border);
        textColor = ImGui::getColorU32(ImGui::Color::Text);

        const float rounding = style.FrameRounding;
        drawList->AddRectFilled(mainRect.Min, mainRect.Max, mainColor, rounding, ImDrawFlags_RoundCornersLeft);
        drawList->AddRectFilled(arrowRect.Min, arrowRect.Max, arrowColor, rounding, ImDrawFlags_RoundCornersRight);
        drawList->AddRect(totalRect.Min, totalRect.Max, borderColor, rounding);

        const ImVec2 sepTop(arrowRect.Min.x, totalRect.Min.y + 1);
        const ImVec2 sepBottom(arrowRect.Min.x, totalRect.Max.y - 1);
        drawList->AddLine(sepTop, sepBottom, borderColor);

        const float textHeight = ImGui::measureText(label).y;
        const ImVec2 mainTextPos(
            mainRect.Min.x + style.FramePadding.x,
            mainRect.Min.y + (totalHeight - textHeight) * 0.5f);

        ImGui::pushClipRect(mainRect.Min, mainRect.Max, true);

        ImGui::setCursorScreenPos(mainTextPos);
        ImGui::text(label);

        ImGui::popClipRect();

        const ImVec2 arrowCenter = arrowRect.GetCenter();
        const float arrowSize = arrowWidth * 0.3f;
        const ImVec2 arrowP1(arrowCenter.x - arrowSize * 0.5f, arrowCenter.y - arrowSize * 0.25f);
        const ImVec2 arrowP2(arrowCenter.x + arrowSize * 0.5f, arrowCenter.y - arrowSize * 0.25f);
        const ImVec2 arrowP3(arrowCenter.x, arrowCenter.y + arrowSize * 0.5f);
        drawList->AddTriangleFilled(arrowP1, arrowP2, arrowP3, textColor);

        if (mainHovered && (!mainTooltip.isEmpty()))
        {
            ImGui::setTooltip(mainTooltip);
        }
        else if (arrowHovered && (!arrowTooltip.isEmpty()))
        {
            ImGui::setTooltip(arrowTooltip);
        }

        ImGui::setCursorScreenPos(totalRect.Min);
        ImGui::dummy(totalSize);

        result.mainClicked = mainClicked;
        result.arrowClicked = arrowClicked;
        return result;
    }

    SplitButtonResult renderCustomSplitButton(
        std::function<void()> mainRenderer,
        StringView arrowTooltip,
        StringView mainTooltip)
    {
        return renderCustomSplitButtonWithWidth(
            std::move(mainRenderer),
            ImGui::measureText(" ").x,
            false,
            arrowTooltip,
            mainTooltip);
    }

    SplitButtonResult renderCustomSplitButtonWithWidth(
        std::function<void()> mainRenderer,
        float mainContentWidth,
        bool isOn,
        StringView arrowTooltip,
        StringView mainTooltip)
    {
        SplitButtonResult result;

        if (!mainRenderer)
        {
            return result;
        }

        ImDrawList* drawList = ImGui::GetWindowDrawList();
        ImGuiStyle& style = ImGui::getStyle();

        // Calculate dimensions: compact width based on content
        const float arrowWidth = ImGui::GetFrameHeight();
        const float fontSize = ImGui::GetFontSize();
        const float totalHeight = ImGui::GetFrameHeight();

        const float minMainWidth = style.FramePadding.x * 2.0f + mainContentWidth;

        const ImVec2 cursorPos = ImGui::GetCursorScreenPos();
        const float mainWidth = ImMax(minMainWidth, 0.0f);

        const ImVec2 totalSize(mainWidth + arrowWidth, totalHeight);

        // Define button areas
        const ImRect mainRect(cursorPos, ImVec2(cursorPos.x + mainWidth, cursorPos.y + totalHeight));
        const ImRect arrowRect(ImVec2(cursorPos.x + mainWidth, cursorPos.y),
                               ImVec2(cursorPos.x + totalSize.x, cursorPos.y + totalHeight));
        const ImRect totalRect(cursorPos, ImVec2(cursorPos.x + totalSize.x, cursorPos.y + totalHeight));

        // Handle interactions
        const bool mainHovered = ImGui::isMouseHoveringRect(mainRect.Min, mainRect.Max);
        const bool arrowHovered = ImGui::isMouseHoveringRect(arrowRect.Min, arrowRect.Max);

        const bool mainClicked = mainHovered && ImGui::isMouseClicked(ImGui::MouseButton::Left);
        const bool arrowClicked = arrowHovered && ImGui::isMouseClicked(ImGui::MouseButton::Left);

        // Determine colors based on interaction state
        ImU32 mainColor, arrowColor, borderColor, textColor;

        if (mainClicked)
        {
            mainColor = ImGui::getColorU32(ImGui::Color::ButtonActive);
            arrowColor = ImGui::getColorU32(ImGui::Color::Button);
        }
        else if (arrowClicked)
        {
            mainColor = ImGui::getColorU32(ImGui::Color::Button);
            arrowColor = ImGui::getColorU32(ImGui::Color::ButtonActive);
        }
        else if (mainHovered)
        {
            mainColor = isOn ? ImGui::getColorU32(ImGui::Color::ButtonActive) : ImGui::getColorU32(ImGui::Color::ButtonHovered);
            arrowColor = ImGui::getColorU32(ImGui::Color::Button);
        }
        else if (arrowHovered)
        {
            mainColor = ImGui::getColorU32(ImGui::Color::Button);
            arrowColor = ImGui::getColorU32(ImGui::Color::ButtonHovered);
        }
        else
        {
            mainColor = isOn ? ImGui::getColorU32(ImGui::Color::ButtonActive) : ImGui::getColorU32(ImGui::Color::Button);
            arrowColor = ImGui::getColorU32(ImGui::Color::Button);
        }

        borderColor = ImGui::getColorU32(ImGui::Color::Border);
        textColor = ImGui::getColorU32(ImGui::Color::Text);

        // Draw the split button
        const float rounding = style.FrameRounding;

        // Main button section (rounded on left)
        drawList->AddRectFilled(mainRect.Min, mainRect.Max, mainColor, rounding, ImDrawFlags_RoundCornersLeft);

        // Arrow button section (rounded on right)
        drawList->AddRectFilled(arrowRect.Min, arrowRect.Max, arrowColor, rounding, ImDrawFlags_RoundCornersRight);

        // Border around entire button
        drawList->AddRect(totalRect.Min, totalRect.Max, borderColor, rounding);

        // Separator line between sections
        const ImVec2 sepTop(arrowRect.Min.x, totalRect.Min.y + 1);
        const ImVec2 sepBottom(arrowRect.Min.x, totalRect.Max.y - 1);
        drawList->AddLine(sepTop, sepBottom, borderColor);

        // Render main button content
        const ImVec2 mainTextPos(
            mainRect.Min.x + style.FramePadding.x,
            mainRect.Min.y + (totalHeight - fontSize) * 0.5f);

        ImGui::pushClipRect(mainRect.Min, mainRect.Max, true);
        ImGui::setCursorScreenPos(mainTextPos);

        mainRenderer();

        ImGui::popClipRect();

        // Render arrow
        const ImVec2 arrowCenter = arrowRect.GetCenter();
        const float arrowSize = arrowWidth * 0.3f;
        const ImVec2 arrowP1(arrowCenter.x - arrowSize * 0.5f, arrowCenter.y - arrowSize * 0.25f);
        const ImVec2 arrowP2(arrowCenter.x + arrowSize * 0.5f, arrowCenter.y - arrowSize * 0.25f);
        const ImVec2 arrowP3(arrowCenter.x, arrowCenter.y + arrowSize * 0.5f);

        drawList->AddTriangleFilled(arrowP1, arrowP2, arrowP3, textColor);

        // Handle tooltips
        if (mainHovered && (!mainTooltip.isEmpty()))
        {
            ImGui::setTooltip(mainTooltip);
        }
        else if (arrowHovered && (!arrowTooltip.isEmpty()))
        {
            ImGui::setTooltip(arrowTooltip);
        }

        // Advance cursor to the end of the drawn button in the same row
        ImGui::setCursorScreenPos(totalRect.Min);
        ImGui::dummy(totalSize);

        result.mainClicked = mainClicked;
        result.arrowClicked = arrowClicked;

        return result;
    }
}
