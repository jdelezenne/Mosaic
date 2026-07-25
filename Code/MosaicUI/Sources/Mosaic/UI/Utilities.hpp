#pragma once

#include "Mosaic/UI/Codicon/Codicon.hpp"
#include "Mosaic/UI/Codicon/Constants.hpp"
#include "Mosaic/UI/Codicon/Mappings.hpp"
#include "Mosaic/UI/Common.hpp"

#include <functional>

namespace Mosaic::UI::Layout
{
    inline StringView getLabelText(StringView label)
    {
        usize position = label.findFirst("##");
        if (position != StringView::InvalidIndex)
        {
            return label.substring(0, position);
        }

        return label;
    }

    inline ImVec2 getItemSpacing()
    {
        ImGuiStyle const& style = ImGui::getStyle();

        return style.ItemSpacing;
    }

    inline float measureButtonWidth(StringView label)
    {
        ImGuiStyle const& style = ImGui::getStyle();

        int const width = ImGui::measureText(label).x;
        return width + style.FramePadding.x * 2.0f;
    }

    inline float getToolBarHeight()
    {
        return ImGui::getFrameHeight();
    }

    inline float getStatusBarHeight()
    {
        return ImGui::getTextLineHeight();
    }

    inline bool beginToolBar(StringView id)
    {
        ImGui::pushStyleVar(ImGui::StyleVar::WindowRounding, 2.0f);
        ImGui::pushStyleVar(ImGui::StyleVar::WindowPadding, ImVec2(0.0f, 0.0f));
        ImGui::pushStyleVar(ImGui::StyleVar::FramePadding, ImVec2(2.0f, 2.0f));

        ImGui::WindowFlags windowFlags = ImGui::WindowFlags::NoScrollbar | ImGui::WindowFlags::NoScrollWithMouse;
        return ImGui::beginChild(id, ImVec2(0, getToolBarHeight()), ImGui::ChildFlags::None, windowFlags);
    }

    inline void endToolBar()
    {
        ImGui::endChild();

        ImGui::popStyleVar(3);
    }

    inline bool beginStatusBar(StringView id)
    {
        ImGui::pushStyleVar(ImGui::StyleVar::WindowRounding, 2.0f);
        ImGui::pushStyleVar(ImGui::StyleVar::WindowPadding, ImVec2(0.0f, 0.0f));

        ImGui::WindowFlags windowFlags = ImGui::WindowFlags::NoScrollbar | ImGui::WindowFlags::NoScrollWithMouse;
        return ImGui::beginChild(id, ImVec2(0, getStatusBarHeight()), ImGui::ChildFlags::None, windowFlags);
    }

    inline void endStatusBar()
    {
        ImGui::endChild();

        ImGui::popStyleVar(2);
    }

    inline void renderToolBarButton(StringView label, StringView tooltip, bool enabled, std::function<void()> const& action)
    {
        ImGui::WithDisabled(!enabled);

        if (ImGui::button(label))
        {
            action();
        }

        if (ImGui::isItemHovered())
        {
            ImGui::setTooltip(tooltip);
        }
    }

    struct WithToolBar final
    {
        bool open = false;

    public:
        explicit WithToolBar(StringView id)
        {
            open = beginToolBar(id);
        }

        ~WithToolBar()
        {
            endToolBar();
        }

        operator bool() const
        {
            return open;
        }

        MOSAIC_NON_COPYABLE_NON_MOVABLE(WithToolBar)
    };

    struct WithStatusBar final
    {
        bool open = false;

    public:
        explicit WithStatusBar(StringView id)
        {
            open = beginStatusBar(id);
        }

        ~WithStatusBar()
        {
            endStatusBar();
        }

        operator bool() const
        {
            return open;
        }

        MOSAIC_NON_COPYABLE_NON_MOVABLE(WithStatusBar)
    };
}

namespace Mosaic::UI
{
    // Type aliases for std::function parameters
    /// @brief Callback function for UI rendering operations
    using RenderCallback = std::function<void()>;

#pragma region Font Management

    /// @brief RAII helper for font management - automatically pops font on destruction
    class ScopedFont
    {
    private:
        bool fontPushed = false;

    public:
        explicit ScopedFont(ImFont* font);
        ~ScopedFont();

        MOSAIC_NON_COPYABLE_NON_MOVABLE(ScopedFont)

        bool isActive() const
        {
            return fontPushed;
        }
    };

    /// @brief RAII helper for font scale management - automatically resets scale on destruction
    class ScopedFontScale
    {
    private:
        float originalScale = 1.0f;
        bool scaleChanged = false;

    public:
        explicit ScopedFontScale(float scale);
        ~ScopedFontScale();

        MOSAIC_NON_COPYABLE_NON_MOVABLE(ScopedFontScale)
    };

    /// @brief RAII helper for combined font and scale management
    class ScopedFontAndScale
    {
    private:
        ScopedFont scopedFont;
        ScopedFontScale scopedScale;

    public:
        ScopedFontAndScale(ImFont* font, float scale);
        bool isFontActive() const
        {
            return scopedFont.isActive();
        }
    };

    /// @brief Common font scale presets
    namespace Scale
    {
        constexpr float Small = 0.8f;
        constexpr float Normal = 1.0f;
        constexpr float Large = 1.2f;
        constexpr float Larger = 1.4f;
        constexpr float ExtraLarge = 1.8f;
        constexpr float Huge = 2.0f;
        constexpr float ExtraHuge = 2.5f;
    }

    // Font getters
    ImFont* getBoldFont();
    ImFont* getItalicFont();
    ImFont* getMonospaceFont();

    // Font cache management
    void invalidateFontCache();

    // Font execution helpers
    bool withBoldFont(RenderCallback const& func);
    bool withItalicFont(RenderCallback const& func);
    bool withMonospaceFont(RenderCallback const& func);
    bool withFont(ImFont* font, RenderCallback const& func);
    void withFontScale(float scale, RenderCallback const& func);
    bool withFontAndScale(ImFont* font, float scale, RenderCallback const& func);
    bool withBoldFontAndScale(float scale, RenderCallback const& func);
    bool withItalicFontAndScale(float scale, RenderCallback const& func);
    bool withMonospaceFontAndScale(float scale, RenderCallback const& func);

    // Font text helpers
    void textBold(StringView text);
    void textItalic(StringView text);
    void textMonospace(StringView text);
    void textScaled(StringView text, float scale);
    void textBoldScaled(StringView text, float scale);
    void textItalicScaled(StringView text, float scale);
    void textMonospaceScaled(StringView text, float scale);

#pragma endregion

#pragma region Style Management

    /// @brief Automatically pops colors on destruction
    class ScopedStyleColors
    {
    private:
        int colorCount = 0;

    public:
        ScopedStyleColors() = default;
        ~ScopedStyleColors();

        MOSAIC_NON_COPYABLE_NON_MOVABLE(ScopedStyleColors)

        void pushColor(ImGui::Color colorId, ImU32 color);
        void pushColor(ImGui::Color colorId, ImVec4 const& color);
    };

    /// @brief Automatically pops vars on destruction
    class ScopedStyleVars
    {
    private:
        int varCount = 0;

    public:
        ScopedStyleVars() = default;
        ~ScopedStyleVars();

        MOSAIC_NON_COPYABLE_NON_MOVABLE(ScopedStyleVars)

        void pushVar(ImGui::StyleVar varId, float value);
        void pushVar(ImGui::StyleVar varId, ImVec2 const& value);
    };

    // Common style patterns from actual codebase usage
    void withTransparentButton(RenderCallback const& func);
    void withDialogStyle(RenderCallback const& func);
    void withNoPaddingChild(StringView id, ImVec2 const& size, RenderCallback const& func);
    void withSearchInputStyle(RenderCallback const& func);
    void withToolBarButton(RenderCallback const& func, bool enabled = true);
    void withToolBarButton(StringView commandId, StringView icon, bool enabled = true);
    void withToolBarButton(StringView commandId);

    // Toggle push-button: looks like ImGui::button, behaves like a checkbox (retained pressed state)
    // Overload that manages the boolean state and returns true if click occurred
    bool togglePushButton(StringView label, bool* value, ImVec2 const& size = ImVec2(0, 0));
    // Overload that colors as pressed when value==true; returns true if clicked (caller flips value)
    bool togglePushButton(StringView label, bool value, ImVec2 const& size = ImVec2(0, 0));

    // Switch: iOS/macOS-style toggle with optional left label (like Combo)
    // Returns true if the switch was clicked (state may have toggled)
    bool toggleSwitch(StringView label, bool* value, float width = 0.0f);

    // Button that opens a popup menu with configurable positioning
    // Returns true if the button was clicked this frame
    // @param alignWithButton: true = align popup with button bottom-left, false = position at mouse cursor bottom-right
    bool popupMenuButton(
        StringView label,
        StringView popupId,
        RenderCallback const& renderMenu,
        ImVec2 const& size = ImVec2(0, 0),
        bool alignWithButton = false);

#pragma endregion

#pragma region Layout Helpers

    void spacing(float pixels = -1.0f);  // Default uses style spacing
    void sameLine(float spacing = 0.0f);
    void separator();
    void dummy(float width, float height);
    void renderVerticalSeparator();

    // Text alignment helpers
    void centerText(StringView text);
    void centerTextInWidth(StringView text, float width);

    // Child window helpers
    void childWindow(StringView id, ImVec2 const& size, ImGuiChildFlags childFlags, RenderCallback const& func);
    void scrollableChild(StringView id, ImVec2 const& size, RenderCallback const& func);

#pragma endregion

#pragma region Shortcut Helpers

    /// @brief Get platform-specific primary modifier symbol for menu shortcuts
    /// @return "⌘" on macOS, "Ctrl+" on other platforms
    inline char const* getPrimaryModifierLabel()
    {
#ifdef __APPLE__
        return "⌘";
#else
        return "Ctrl+";
#endif
    }

    /// @brief Format a keyboard shortcut label with platform-specific primary modifier
    /// @param key The key part of the shortcut (e.g., "1", "H", "A")
    /// @return Formatted shortcut string (e.g., "⌘1" on macOS, "Ctrl+1" elsewhere)
    inline String formatShortcut(StringView key)
    {
        return String(getPrimaryModifierLabel()) + String(key);
    }

#pragma endregion

}
