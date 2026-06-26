#pragma once

#include "Mosaic/Core/Common.hpp"

#include <functional>
#include <initializer_list>

namespace Mosaic::UI
{
    namespace Toolbar
    {
        // RAII helper class to manage toolbar style variables safely
        class ToolbarScope
        {
        private:
            bool isActive = false;
            int styleVarCount = 0;

        public:
            ToolbarScope(const char* id, bool withBorder = false)
            {
                const ImGuiStyle& style = ImGui::getStyle();
                const float toolbarHeight = ImGui::GetFrameHeight() + style.FramePadding.y * 2.0f;

                ImGui::WindowFlags windowFlags = ImGui::WindowFlags::NoScrollbar | ImGui::WindowFlags::NoScrollWithMouse;
                if (!withBorder)
                {
                    windowFlags |= ImGui::WindowFlags::NoBackground;
                }

                // Push style variables with tracking
                ImGui::pushStyleVar(ImGui::StyleVar::WindowRounding, 0.0f);
                ImGui::pushStyleVar(ImGui::StyleVar::WindowPadding, ImVec2(style.WindowPadding.x, style.WindowPadding.y));
                styleVarCount = 2;

                isActive = ImGui::beginChild(id, ImVec2(0, toolbarHeight), withBorder ? ImGui::ChildFlags::None : ImGui::ChildFlags::Borders, windowFlags);
            }

            ~ToolbarScope()
            {
                ImGui::endChild();

                if (styleVarCount > 0)
                {
                    ImGui::popStyleVar(styleVarCount);
                }
            }

            // Non-copyable, non-movable
            MOSAIC_NON_COPYABLE_NON_MOVABLE(ToolbarScope)

            operator bool() const
            {
                return isActive;
            }
        };

        // Legacy function for backward compatibility - deprecated
        inline bool begin(const char* id, bool withBorder = false)
        {
            const ImGuiStyle& style = ImGui::getStyle();
            const float toolbarHeight = ImGui::GetFrameHeight();

            ImGui::WindowFlags windowFlags = ImGui::WindowFlags::NoScrollbar | ImGui::WindowFlags::NoScrollWithMouse;
            if (!withBorder)
            {
                windowFlags |= ImGui::WindowFlags::NoBackground;
            }

            ImGui::pushStyleVar(ImGui::StyleVar::WindowRounding, 0.0f);
            ImGui::pushStyleVar(ImGui::StyleVar::WindowPadding, ImVec2(style.WindowPadding.x, style.WindowPadding.y));

            return ImGui::beginChild(id, ImVec2(0, toolbarHeight), withBorder ? ImGui::ChildFlags::None : ImGui::ChildFlags::Borders, windowFlags);
        }

        inline void end()
        {
            ImGui::endChild();
            ImGui::popStyleVar(2);
        }

        // Helper function to get the total height consumed by a toolbar
        inline float getHeight(bool withBorder = false)
        {
            const ImGuiStyle& style = ImGui::getStyle();
            float height = ImGui::GetFrameHeight();

            // Add padding (top + bottom)
            height += style.WindowPadding.y * 2.0f;

            // Add border thickness if border is enabled
            if (withBorder)
            {
                height += style.ChildBorderSize * 2.0f;
            }

            return height;
        }

        // Flexible spacer that consumes all remaining horizontal space on the current line
        inline void spring()
        {
            ImGui::sameLine(0.0f, 0.0f);
            float const avail = ImGui::getContentSize().x;
            if (avail > 0.0f)
            {
                ImGui::dummy(ImVec2(avail, 0.0f));
            }
            ImGui::sameLine(0.0f, 0.0f);
        }

        // For inputs/sliders/combo that honor item width
        inline void stretchNextItem()
        {
            ImGui::setNextItemWidth(ImGui::getContentSize().x);
        }

        // For buttons to fill the remaining width
        inline bool stretchButton(const char* label, float height = 0.0f)
        {
            return ImGui::button(label, ImVec2(ImGui::getContentSize().x, height));
        }

        // Calculate the visible part of a label (stop at "##")
        inline int visibleLabelLength(const char* label)
        {
            int len = 0;

            for (const char* p = label; *p != '\0'; ++p, ++len)
            {
                if (*p == '#' && *(p + 1) == '#')
                {
                    break;
                }
            }

            return len;
        }

        inline float calcButtonWidth(const char* label)
        {
            ImGuiStyle const& style = ImGui::getStyle();
            int const len = visibleLabelLength(label);
            ImVec2 const text = ImGui::measureText(label, label + len);
            return text.x + style.FramePadding.x * 2.0f;
        }

        inline float calcButtonsWidth(std::initializer_list<const char*> labels)
        {
            ImGuiStyle const& style = ImGui::getStyle();
            float total = 0.0f;
            int count = 0;

            for (auto label : labels)
            {
                total += calcButtonWidth(label);
                ++count;
            }

            if (count > 1)
            {
                total += style.ItemSpacing.x * static_cast<float>(count - 1);
            }

            return total;
        }

        // Single row: [left] [stretch] [right], where right is kept visible and right-aligned
        inline void rowWithRightWidth(
            std::function<void()> const& left,
            std::function<void(float)> const& renderStretch,
            float rightWidth,
            std::function<void()> const& renderRight)
        {
            ImGuiStyle const& style = ImGui::getStyle();

            if (left)
            {
                left();
            }

            ImGui::sameLine();

            float const avail = ImGui::getContentSize().x;
            float stretchWidth = avail - rightWidth - style.ItemSpacing.x;
            if (stretchWidth < 0.0f)
                stretchWidth = 0.0f;

            if (renderStretch)
            {
                ImGui::setNextItemWidth(stretchWidth);
                renderStretch(stretchWidth);
            }

            ImGui::sameLine();
            float const pad = ImGui::getContentSize().x - rightWidth;
            if (pad > 0.0f)
            {
                ImGui::dummy(ImVec2(pad, 0.0f));
                ImGui::sameLine();
            }

            if (renderRight)
            {
                renderRight();
            }
        }

        inline void rowWithRightButtons(
            std::function<void()> const& left,
            std::function<void(float)> const& renderStretch,
            std::initializer_list<const char*> rightLabels,
            std::function<void()> const& renderRight)
        {
            float const rightWidth = calcButtonsWidth(rightLabels);
            rowWithRightWidth(left, renderStretch, rightWidth, renderRight);
        }

        // Advanced layout: automatic measurement of right content for maximum flexibility
        // This implements the "measure-then-render" pattern suggested by the user
        inline void rowWithAutoLayout(
            std::function<void()> const& renderLeft,
            std::function<void(float)> const& renderStretch,
            std::function<void()> const& renderRight)
        {
            ImGuiStyle const& style = ImGui::getStyle();

            // Step 1: Save current cursor position
            ImVec2 const savedCursor = ImGui::GetCursorPos();
            float const totalAvailable = ImGui::getContentSize().x;

            // Step 2: Measure right content by rendering it invisibly
            float rightWidth = 0.0f;
            if (renderRight)
            {
                // Create an invisible group to measure the right content
                ImGui::pushStyleVar(ImGui::StyleVar::Alpha, 0.0f); // Make invisible
                ImGui::beginGroup();

                renderRight();

                ImGui::endGroup();
                ImVec2 const groupSize = ImGui::GetItemRectSize();
                rightWidth = groupSize.x;
                ImGui::popStyleVar(); // Restore visibility
            }

            // Step 3: Reset cursor to saved position and render left content
            ImGui::SetCursorPos(savedCursor);

            float leftWidth = 0.0f;
            if (renderLeft)
            {
                ImGui::beginGroup();
                renderLeft();
                ImGui::endGroup();
                leftWidth = ImGui::GetItemRectSize().x;
            }

            // Step 4: Calculate stretch width with proper spacing
            ImGui::sameLine();
            float stretchWidth = totalAvailable - leftWidth - rightWidth;
            if (leftWidth > 0.0f && rightWidth > 0.0f)
            {
                stretchWidth -= style.ItemSpacing.x * 2.0f; // Left-stretch and stretch-right spacing
            }
            else if (leftWidth > 0.0f || rightWidth > 0.0f)
            {
                stretchWidth -= style.ItemSpacing.x; // Single spacing
            }

            if (stretchWidth < 0.0f)
                stretchWidth = 0.0f;

            // Step 5: Render stretch content with calculated width
            if (renderStretch && stretchWidth > 0.0f)
            {
                ImGui::setNextItemWidth(stretchWidth);
                renderStretch(stretchWidth);
            }

            // Step 6: Position and render right content
            if (renderRight && rightWidth > 0.0f)
            {
                // Calculate exact position for right content
                ImGui::sameLine();
                float const currentPos = ImGui::GetCursorPosX();
                float const rightPos = savedCursor.x + totalAvailable - rightWidth;
                float const padding = rightPos - currentPos;

                if (padding > 0.0f)
                {
                    ImGui::dummy(ImVec2(padding, 0.0f));
                    ImGui::sameLine();
                }

                renderRight();
            }
        }

        // Simplified version for cases where you want flexible content in middle
        // without complex width calculations
        inline void flexibleRow(
            std::function<void()> const& renderLeft,
            std::function<void(float)> const& renderStretch,
            std::function<void()> const& renderRight)
        {
            rowWithAutoLayout(renderLeft, renderStretch, renderRight);
        }

        // Ultimate flexibility: automatically distribute multiple stretch items
        // This is the most advanced layout that handles complex multi-item distribution
        inline void autoDistributeRow(
            std::function<void()> const& renderLeft,
            Vector<std::function<void(float)>> const& stretchItems,
            std::function<void()> const& renderRight)
        {
            ImGuiStyle const& style = ImGui::getStyle();

            // Step 1: Measure right content
            ImVec2 const savedCursor = ImGui::GetCursorPos();
            float const totalAvailable = ImGui::getContentSize().x;

            float rightWidth = 0.0f;
            if (renderRight)
            {
                ImGui::pushStyleVar(ImGui::StyleVar::Alpha, 0.0f);
                ImGui::beginGroup();
                renderRight();
                ImGui::endGroup();
                rightWidth = ImGui::GetItemRectSize().x;
                ImGui::popStyleVar();
            }

            // Step 2: Reset and render left content
            ImGui::SetCursorPos(savedCursor);

            float leftWidth = 0.0f;
            if (renderLeft)
            {
                ImGui::beginGroup();
                renderLeft();
                ImGui::endGroup();
                leftWidth = ImGui::GetItemRectSize().x;
            }

            // Step 3: Calculate total stretch width
            ImGui::sameLine();
            float totalStretchWidth = totalAvailable - leftWidth - rightWidth;
            int spacingCount = 0;
            if (leftWidth > 0.0f)
                spacingCount++;
            if (rightWidth > 0.0f)
                spacingCount++;
            if (stretchItems.getCount() > 1)
                spacingCount += static_cast<int>(stretchItems.getCount()) - 1;

            totalStretchWidth -= style.ItemSpacing.x * static_cast<float>(spacingCount);
            if (totalStretchWidth < 0.0f)
                totalStretchWidth = 0.0f;

            // Step 4: Distribute width equally among stretch items
            float itemWidth = stretchItems.isEmpty() ? 0.0f : (totalStretchWidth / static_cast<float>(stretchItems.getCount()));

            // Step 5: Render stretch items
            for (size_t i = 0; i < stretchItems.getCount(); ++i)
            {
                if (i > 0)
                    ImGui::sameLine();
                ImGui::setNextItemWidth(itemWidth);
                stretchItems[i](itemWidth);
            }

            // Step 6: Position and render right content
            if (renderRight && rightWidth > 0.0f)
            {
                ImGui::sameLine();
                float const currentPos = ImGui::GetCursorPosX();
                float const rightPos = savedCursor.x + totalAvailable - rightWidth;
                float const padding = rightPos - currentPos;

                if (padding > 0.0f)
                {
                    ImGui::dummy(ImVec2(padding, 0.0f));
                    ImGui::sameLine();
                }

                renderRight();
            }
        }
    }
}
