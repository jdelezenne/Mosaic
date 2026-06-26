#include "Mosaic/UI/SearchBox.hpp"

#include "Mosaic/UI/ImGui.hpp"

#include <cstring>

namespace Mosaic::UI
{
    SearchBox::SearchBox()
    {
    }

    bool SearchBox::render(
        StringView label,
        String& searchQuery,
        StringView placeholder,
        float width,
        OnEnterCallback onEnter)
    {
        // Calculate widget dimensions
        float searchHeight = ImGui::measureText("A").y + ImGui::getStyle().FramePadding.y * 2.0f;
        float searchWidth = (width < 0.0f) ? ImGui::getContentSize().x : width;
        ImVec2 searchSize = ImVec2(searchWidth, searchHeight);

        // Setup widget position
        ImVec2 searchPos = ImGui::GetCursorScreenPos();
        ImDrawList* drawList = ImGui::GetWindowDrawList();
        ImGuiStyle const& style = ImGui::getStyle();

        // Check if mouse is hovering over the SearchBox bounds
        ImVec2 searchEnd = ImVec2(searchPos.x + searchSize.x, searchPos.y + searchSize.y);
        bool isSearchBoxHovered = ImGui::isMouseHoveringRect(searchPos, searchEnd);

        // Colors
        ImU32 frameColor = ImGui::getColorU32(isSearchBoxHovered ? ImGui::Color::FrameBgHovered : ImGui::Color::FrameBg);
        ImU32 borderColor = ImGui::getColorU32(ImGui::Color::Border);
        ImU32 hintColor = ImGui::getColorU32(ImGui::Color::TextDisabled);

        // Draw frame background
        drawList->AddRectFilled(searchPos, ImVec2(searchPos.x + searchSize.x, searchPos.y + searchSize.y), frameColor, style.FrameRounding);
        drawList->AddRect(searchPos, ImVec2(searchPos.x + searchSize.x, searchPos.y + searchSize.y), borderColor, style.FrameRounding);

        // Icon dimensions and positions
        float iconSize = searchHeight * 0.6f;
        float iconY = searchPos.y + (searchHeight - iconSize) * 0.5f;
        float leftIconX = searchPos.x + style.FramePadding.x;
        float rightIconX = searchPos.x + searchSize.x - style.FramePadding.x - iconSize;

        // Draw search icon (magnifying glass) on the left
        ImVec2 searchIconCenter = ImVec2(leftIconX + iconSize * 0.5f, iconY + iconSize * 0.5f);
        drawSearchIcon(searchIconCenter.x, searchIconCenter.y, iconSize, hintColor);

        // Check if we have search text and handle focus state
        bool hasSearchText = !searchQuery.isEmpty();

        // Calculate text input area (between the icons)
        float textLeftPadding = leftIconX + iconSize + style.ItemSpacing.x;
        float textRightPadding = hasSearchText ? (rightIconX - style.ItemSpacing.x) : (searchPos.x + searchSize.x - style.FramePadding.x);
        float textWidth = textRightPadding - textLeftPadding;

        // Position cursor for text input - properly center it vertically
        float textHeight = ImGui::measureText("A").y;
        float textY = searchPos.y + (searchHeight - textHeight) * 0.5f;
        ImGui::setCursorScreenPos(ImVec2(textLeftPadding, textY));

        // Handle focusing the search input if requested
        if (shouldFocusSearch)
        {
            ImGui::SetKeyboardFocusHere(0);
            shouldFocusSearch = false;
        }

        // Store original text for comparison
        String originalText = searchQuery;

        ImGui::pushStyleVar(ImGui::StyleVar::FrameBorderSize, 0);
        ImGui::pushStyleVar(ImGui::StyleVar::FramePadding, ImVec2(0, 0));
        ImGui::pushStyleVar(ImGui::StyleVar::FrameRounding, 0);
        ImGui::pushStyleColor(ImGui::Color::FrameBg, IM_COL32_BLACK_TRANS);

        ImGui::PushItemWidth(textWidth);

        // Use EnterReturnsTrue; detect raw key edge ourselves to avoid routing suppression
        ImGui::InputTextFlags flags = autoSelectOnFocus ? ImGui::InputTextFlags::AutoSelectAll : ImGui::InputTextFlags::None;
        flags |= ImGui::InputTextFlags::EnterReturnsTrue;
        ImGui::inputTextWithHint(label, placeholder, searchQuery, flags);

        // Capture input active state now (before drawing other widgets)
        bool const inputActive = ImGui::isItemActive();

        ImGui::PopItemWidth();
        ImGui::popStyleColor();
        ImGui::popStyleVar(3);

        bool textChanged = (originalText != searchQuery);

        // Draw clear button (X) on the right if we have text
        if (hasSearchText)
        {
            ImVec2 clearIconCenter = ImVec2(rightIconX + iconSize * 0.5f, iconY + iconSize * 0.5f);
            drawClearIcon(clearIconCenter.x, clearIconCenter.y, iconSize, hintColor);

            // Check for clear button click
            if (ImGui::isMouseHoveringRect(ImVec2(rightIconX, iconY), ImVec2(rightIconX + iconSize, iconY + iconSize)) && ImGui::isMouseClicked(ImGui::MouseButton::Left))
            {
                searchQuery.removeAll();
                shouldFocusSearch = true;
                textChanged = true;
            }
        }

        // Invoke onEnter if Enter was just pressed this frame while input is active
        if (onEnter && inputActive)
        {
            if (ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter))
            {
                onEnter();
            }
        }

        // Set cursor position to end of the SearchBox for proper layout
        ImGui::setCursorScreenPos(searchPos);
        ImGui::dummy(searchSize);

        return textChanged;
    }

    void SearchBox::setFocusRequested(bool focus)
    {
        shouldFocusSearch = focus;
    }

    bool SearchBox::isFocused() const
    {
        return ImGui::isItemActive();
    }

    void SearchBox::clear(char* buffer, bool focus)
    {
        buffer[0] = '\0';
        if (focus)
        {
            shouldFocusSearch = true;
        }
    }

    void SearchBox::clear(String& searchQuery, bool focus)
    {
        searchQuery.removeAll();
        if (focus)
        {
            shouldFocusSearch = true;
        }
    }

    void SearchBox::setAutoSelectOnFocus(bool autoSelect)
    {
        autoSelectOnFocus = autoSelect;
    }

    bool SearchBox::getAutoSelectOnFocus() const
    {
        return autoSelectOnFocus;
    }

    void SearchBox::drawSearchIcon(float centerX, float centerY, float size, unsigned int color)
    {
        ImDrawList* drawList = ImGui::GetWindowDrawList();
        float radius = size * 0.35f;

        // Draw magnifying glass circle
        drawList->AddCircle(ImVec2(centerX, centerY), radius, color, 12, 1.5f);

        // Draw handle
        ImVec2 handleStart = ImVec2(centerX + radius * 0.7f, centerY + radius * 0.7f);
        ImVec2 handleEnd = ImVec2(handleStart.x + size * 0.2f, handleStart.y + size * 0.2f);
        drawList->AddLine(handleStart, handleEnd, color, 1.5f);
    }

    void SearchBox::drawClearIcon(float centerX, float centerY, float size, unsigned int color)
    {
        ImDrawList* drawList = ImGui::GetWindowDrawList();
        float crossSize = size * 0.25f;

        // Draw X lines
        drawList->AddLine(ImVec2(centerX - crossSize, centerY - crossSize),
                          ImVec2(centerX + crossSize, centerY + crossSize),
                          color,
                          1.5f);
        drawList->AddLine(ImVec2(centerX + crossSize, centerY - crossSize),
                          ImVec2(centerX - crossSize, centerY + crossSize),
                          color,
                          1.5f);
    }
}
