#include "Mosaic/UI/Breadcrumb.hpp"
#include "Mosaic/UI/ImGui.hpp"

namespace Mosaic
{
    Breadcrumb::Result Breadcrumb::render(StringView id, Vector<Segment> const& segments, float width, LeadingIcon const* leadingIcon)
    {
        Result result;
        ImGuiStyle const& style = ImGui::getStyle();
        ImDrawList* drawList = ImGui::GetWindowDrawList();

        float const height = ImGui::GetFrameHeight();
        ImVec2 const startPos = ImGui::GetCursorScreenPos();
        float const availableWidth = (width < 0.0f) ? ImGui::getContentSize().x : width;
        ImVec2 const size = ImVec2(availableWidth, height);

        ImU32 const frameColor = ImGui::getColorU32(ImGui::Color::FrameBg);
        ImU32 const borderColor = ImGui::getColorU32(ImGui::Color::Border);
        ImU32 const textColor = ImGui::getColorU32(ImGui::Color::Text);
        ImU32 const hoverColor = ImGui::getColorU32(ImGui::Color::ButtonHovered);

        // Frame
        drawList->AddRectFilled(startPos, ImVec2(startPos.x + size.x, startPos.y + size.y), frameColor, style.FrameRounding);
        drawList->AddRect(startPos, ImVec2(startPos.x + size.x, startPos.y + size.y), borderColor, style.FrameRounding);

        // Layout and clipping
        float const contentMinX = startPos.x + style.FramePadding.x;
        float const contentMaxX = startPos.x + size.x - style.FramePadding.x;
        float cursorX = contentMinX;
        float const centerY = startPos.y + size.y * 0.5f;
        int const count = static_cast<int>(segments.getCount());

        ImGui::pushID(id);
        ImGui::pushClipRect(startPos, ImVec2(startPos.x + size.x, startPos.y + size.y), true);

        if (leadingIcon != nullptr && leadingIcon->type != LeadingIcon::Type::None)
        {
            if (leadingIcon->type == LeadingIcon::Type::Text)
            {
                ImVec2 const iconSize = ImGui::measureText(leadingIcon->text);
                float const iconWidth = iconSize.x + ImGui::getStyle().FramePadding.x;
                if (cursorX + iconWidth <= contentMaxX)
                {
                    ImVec2 const iconPos(cursorX, centerY - iconSize.y * 0.5f);
                    drawList->AddText(iconPos, textColor, leadingIcon->text.asPointer());
                    cursorX += iconWidth + ImGui::getStyle().ItemSpacing.x;
                }
            }
            else if (leadingIcon->type == LeadingIcon::Type::Image && leadingIcon->textureId != 0)
            {
                float const iconSize = (leadingIcon->imageSize > 0.0f) ? leadingIcon->imageSize : (ImGui::GetFrameHeight() * 0.8f);
                float const iconWidth = iconSize + ImGui::getStyle().FramePadding.x;
                if (cursorX + iconWidth <= contentMaxX)
                {
                    ImVec2 const min(cursorX, centerY - iconSize * 0.5f);
                    ImVec2 const max(min.x + iconSize, min.y + iconSize);
                    drawList->AddImage((ImTextureID)leadingIcon->textureId, min, max);
                    cursorX += iconWidth + ImGui::getStyle().ItemSpacing.x;
                }
            }
        }
        for (int i = 0; i < count; ++i)
        {
            Segment const& seg = segments[i];
            ImVec2 const labelSize = ImGui::measureText(seg.label);
            float itemWidth = labelSize.x + style.FramePadding.x * 2.0f;

            // If the full item would overflow, try truncating text to fit
            bool const wouldOverflow = (cursorX + itemWidth) > contentMaxX;
            String displayLabel = seg.label;
            if (wouldOverflow)
            {
                float const maxTextWidth = std::max(0.0f, contentMaxX - cursorX - style.FramePadding.x);
                if (maxTextWidth <= 0.0f)
                {
                    break; // No space left for this or further segments
                }

                // Truncate with ellipsis to fit available width
                String const ellipsis = "...";
                ImVec2 const ellipsisSize = ImGui::measureText(ellipsis);
                float const targetWidth = std::max(0.0f, maxTextWidth - ellipsisSize.x);

                int left = 0;
                int right = static_cast<int>(displayLabel.getCount());
                int best = 0;
                while (left <= right)
                {
                    int mid = (left + right) / 2;
                    String test = displayLabel.substring(0, mid);
                    ImVec2 const testSize = ImGui::measureText(test);

                    if (testSize.x <= targetWidth)
                    {
                        best = mid;
                        left = mid + 1;
                    }
                    else
                    {
                        right = mid - 1;
                    }
                }

                displayLabel = displayLabel.substring(0, best) + ellipsis;
                ImVec2 const displaySize = ImGui::measureText(displayLabel);
                itemWidth = displaySize.x + style.FramePadding.x * 2.0f;
            }

            ImVec2 const itemMin(cursorX, startPos.y);
            ImVec2 const itemMax(std::min(cursorX + itemWidth, contentMaxX), startPos.y + size.y);

            // Hit region button with unique ID per segment
            ImGui::pushID(i);
            ImGui::setCursorScreenPos(itemMin);
            ImGui::invisibleButton("seg", ImVec2(itemMax.x - itemMin.x, size.y));
            bool const hovered = ImGui::isItemHovered();
            bool const clicked = ImGui::isItemClicked(ImGui::MouseButton::Left);
            bool const rightClicked = ImGui::isItemClicked(ImGui::MouseButton::Right);

            // Visuals
            if (hovered)
            {
                drawList->AddRectFilled(itemMin, itemMax, hoverColor, style.FrameRounding);
            }
            ImVec2 const actualLabelSize = ImGui::measureText(displayLabel);
            drawList->AddText(ImVec2(itemMin.x + style.FramePadding.x, centerY - actualLabelSize.y * 0.5f), textColor, displayLabel.asPointer());

            if (clicked)
            {
                result.clickedSegmentIndex = i;
                result.clickedPath = seg.path;
            }

            if (rightClicked)
            {
                result.clickedSegmentIndex = i;
                result.clickedPath = seg.path;
                result.rightClicked = true;
            }

            ImGui::popID();

            cursorX += itemWidth;

            // Separator arrow except for last
            if (i < count - 1)
            {
                float const sepWidth = style.ItemSpacing.x + 6.0f; // spacing + arrow
                if (cursorX + sepWidth > contentMaxX)
                {
                    break; // No room for separator or more segments
                }
                ImVec2 const sepMin(cursorX, startPos.y);
                ImVec2 const sepMax(cursorX + sepWidth, startPos.y + size.y);
                // Draw simple ">" separator centered
                char const* arrow = ">";
                ImVec2 const arrowSize = ImGui::measureText(arrow);
                drawList->AddText(ImVec2(sepMin.x + (sepWidth - arrowSize.x) * 0.5f, centerY - arrowSize.y * 0.5f), textColor, arrow);
                cursorX += sepWidth;
            }
        }

        ImGui::popClipRect();

        // Empty space button (click to switch to path text)
        if (cursorX < contentMaxX)
        {
            ImVec2 const emptyMin(cursorX, startPos.y);
            ImVec2 const emptyMax(contentMaxX, startPos.y + size.y);
            ImGui::setCursorScreenPos(emptyMin);
            ImGui::invisibleButton("empty", ImVec2(emptyMax.x - emptyMin.x, size.y));
            if (ImGui::isItemClicked(ImGui::MouseButton::Left))
            {
                result.clickedEmptyArea = true;
            }

            if (ImGui::isItemClicked(ImGui::MouseButton::Right))
            {
                result.rightClickedEmpty = true;
            }
        }

        // Advance layout to consume the widget's rectangle
        ImGui::setCursorScreenPos(startPos);
        ImGui::dummy(size);
        ImGui::popID();

        return result;
    }
}
