#pragma once

#include "Mosaic/Core/Foundation.hpp"

#include <functional>

namespace Mosaic::UI
{
    /// Result of split button interaction
    struct SplitButtonResult
    {
        bool mainClicked = false;
        bool arrowClicked = false;
    };

    /// Renders a split button with integrated main button and dropdown arrow
    /// @param label Main button text
    /// @param arrowTooltip Tooltip for the arrow section
    /// @param mainTooltip Tooltip for the main button section
    /// @return SplitButtonResult indicating which part was clicked
    SplitButtonResult renderSplitButton(
        StringView label,
        StringView arrowTooltip = {},
        StringView mainTooltip = {});

    SplitButtonResult renderSplitButton(
        StringView label,
        bool isOn,
        StringView arrowTooltip = {},
        StringView mainTooltip = {});

    SplitButtonResult renderSplitButtonWithWidth(
        StringView label,
        float mainContentWidth,
        bool isOn,
        StringView arrowTooltip = {},
        StringView mainTooltip = {});

    /// Renders a split button with custom content rendering
    /// @param mainRenderer Function to render main button content (should not render actual button, just content)
    /// @param arrowTooltip Tooltip for the arrow section
    /// @param mainTooltip Tooltip for the main button section
    /// @return SplitButtonResult indicating which part was clicked
    SplitButtonResult renderCustomSplitButton(
        std::function<void()> mainRenderer,
        StringView arrowTooltip = {},
        StringView mainTooltip = {});

    SplitButtonResult renderCustomSplitButton(
        std::function<void()> mainRenderer,
        bool isOn,
        StringView arrowTooltip = {},
        StringView mainTooltip = {});

    SplitButtonResult renderCustomSplitButtonWithWidth(
        std::function<void()> mainRenderer,
        float mainContentWidth,
        bool isOn,
        StringView arrowTooltip = {},
        StringView mainTooltip = {});
}
