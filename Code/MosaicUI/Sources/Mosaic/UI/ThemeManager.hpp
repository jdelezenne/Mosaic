#pragma once

#include "Mosaic/Core/Singleton.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/UI/Common.hpp"

#include <functional>

namespace Mosaic
{
    enum class ThemeVariant
    {
        Dark,
        Light,
        HighContrast,
        DarkHighContrast,
        LightHighContrast,
        Custom,
    };

    struct ColorScheme
    {
        // Background colors
        ImVec4 windowBg{0.12f, 0.12f, 0.12f, 1.0f};
        ImVec4 childBg{0.10f, 0.10f, 0.10f, 1.0f};
        ImVec4 popupBg{0.08f, 0.08f, 0.08f, 0.94f};
        ImVec4 frameBg{0.16f, 0.16f, 0.16f, 1.0f};
        ImVec4 frameBgHovered{0.20f, 0.20f, 0.20f, 1.0f};
        ImVec4 frameBgActive{0.24f, 0.24f, 0.24f, 1.0f};

        // UI Element colors
        ImVec4 titleBg{0.08f, 0.08f, 0.08f, 1.0f};
        ImVec4 titleBgActive{0.15f, 0.15f, 0.15f, 1.0f};
        ImVec4 titleBgCollapsed{0.00f, 0.00f, 0.00f, 0.51f};
        ImVec4 menuBarBg{0.14f, 0.14f, 0.14f, 1.0f};
        ImVec4 scrollbarBg{0.05f, 0.05f, 0.05f, 0.54f};
        ImVec4 scrollbarGrab{0.34f, 0.34f, 0.34f, 1.0f};
        ImVec4 scrollbarGrabHovered{0.40f, 0.40f, 0.40f, 1.0f};
        ImVec4 scrollbarGrabActive{0.56f, 0.56f, 0.56f, 1.0f};
        ImVec4 checkMark{0.33f, 0.67f, 0.86f, 1.0f};
        ImVec4 sliderGrab{0.34f, 0.34f, 0.34f, 1.0f};
        ImVec4 sliderGrabActive{0.56f, 0.56f, 0.56f, 1.0f};
        ImVec4 button{0.20f, 0.20f, 0.20f, 1.0f};
        ImVec4 buttonHovered{0.28f, 0.28f, 0.28f, 1.0f};
        ImVec4 buttonActive{0.35f, 0.35f, 0.35f, 1.0f};
        ImVec4 header{0.22f, 0.22f, 0.22f, 1.0f};
        ImVec4 headerHovered{0.25f, 0.25f, 0.25f, 1.0f};
        ImVec4 headerActive{0.28f, 0.28f, 0.28f, 1.0f};
        ImVec4 separator{0.28f, 0.28f, 0.28f, 0.29f};
        ImVec4 separatorHovered{0.44f, 0.44f, 0.44f, 0.29f};
        ImVec4 separatorActive{0.40f, 0.44f, 0.47f, 1.0f};
        ImVec4 resizeGrip{0.28f, 0.28f, 0.28f, 0.29f};
        ImVec4 resizeGripHovered{0.44f, 0.44f, 0.44f, 0.29f};
        ImVec4 resizeGripActive{0.40f, 0.44f, 0.47f, 1.0f};
        ImVec4 tab{0.18f, 0.18f, 0.18f, 1.0f};
        ImVec4 tabHovered{0.22f, 0.22f, 0.22f, 1.0f};
        ImVec4 tabActive{0.28f, 0.28f, 0.28f, 1.0f};
        ImVec4 tabUnfocused{0.15f, 0.15f, 0.15f, 1.0f};
        ImVec4 tabUnfocusedActive{0.20f, 0.20f, 0.20f, 1.0f};
        ImVec4 dockingPreview{0.33f, 0.67f, 0.86f, 1.0f};
        ImVec4 dockingEmptyBg{0.20f, 0.20f, 0.20f, 1.0f};

        // Text colors
        ImVec4 text{0.90f, 0.90f, 0.90f, 1.0f};
        ImVec4 textDisabled{0.50f, 0.50f, 0.50f, 1.0f};
        ImVec4 textSelectedBg{0.33f, 0.67f, 0.86f, 0.35f};

        // Border colors
        ImVec4 border{0.28f, 0.28f, 0.28f, 0.29f};
        ImVec4 borderShadow{0.00f, 0.00f, 0.00f, 0.24f};

        // Navigation colors
        ImVec4 navHighlight{0.33f, 0.67f, 0.86f, 1.0f};
        ImVec4 navWindowingHighlight{1.00f, 1.00f, 1.00f, 0.70f};
        ImVec4 navWindowingDimBg{0.80f, 0.80f, 0.80f, 0.35f};
        ImVec4 modalWindowDimBg{0.80f, 0.80f, 0.80f, 0.35f};

        // Accent colors for semantic meanings
        ImVec4 accent{0.33f, 0.67f, 0.86f, 1.0f};
        ImVec4 success{0.20f, 0.80f, 0.20f, 1.0f};
        ImVec4 warning{1.00f, 0.60f, 0.20f, 1.0f};
        ImVec4 error{0.90f, 0.20f, 0.20f, 1.0f};
        ImVec4 info{0.40f, 0.70f, 1.00f, 1.0f};
    };

    struct StyleParameters
    {
        // Rounding
        float windowRounding = 6.0f;
        float childRounding = 4.0f;
        float frameRounding = 4.0f;
        float popupRounding = 4.0f;
        float scrollbarRounding = 12.0f;
        float grabRounding = 4.0f;
        float logSliderDeadzone = 4.0f;
        float tabRounding = 4.0f;

        // Borders
        float windowBorderSize = 1.0f;
        float childBorderSize = 1.0f;
        float popupBorderSize = 1.0f;
        float frameBorderSize = 0.0f;
        float tabBorderSize = 0.0f;

        // Spacing
        ImVec2 windowPadding{12.0f, 12.0f};
        ImVec2 framePadding{8.0f, 6.0f};
        ImVec2 cellPadding{6.0f, 6.0f};
        ImVec2 itemSpacing{8.0f, 6.0f};
        ImVec2 itemInnerSpacing{6.0f, 6.0f};
        ImVec2 touchExtraPadding{0.0f, 0.0f};
        float indentSpacing = 25.0f;
        float columnsMinSpacing = 8.0f;
        float scrollbarSize = 16.0f;
        float grabMinSize = 12.0f;

        // Misc
        float alpha = 1.0f;
        float disabledAlpha = 0.60f;
        ImVec2 windowTitleAlign{0.5f, 0.5f};         // Center window titles
        ImVec2 windowMenuButtonPosition{1.0f, 0.0f}; // Right side
        ImGui::ColorEditFlags colorEditFlags = ImGui::ColorEditFlags::None;
        ImVec2 buttonTextAlign{0.5f, 0.5f}; // Center button text
        ImVec2 selectableTextAlign{0.0f, 0.0f};
        ImVec2 displayWindowPadding{19.0f, 19.0f};
        ImVec2 displaySafeAreaPadding{3.0f, 3.0f};
    };

    class ThemeManager
    {
        MOSAIC_SINGLETON(ThemeManager);

    public:
        // Theme management
        void setTheme(ThemeVariant variant);
        ThemeVariant getCurrentTheme() const
        {
            return currentVariant;
        }

        // Custom theme support
        void setCustomTheme(const ColorScheme& colors, const StyleParameters& style);

        // Color access functions - use these instead of hardcoded colors
        ImVec4 getColor(String const& colorName) const;
        ImU32 getColorU32(String const& colorName) const;

        // Semantic color getters
        ImVec4 getAccentColor() const
        {
            return currentColors.accent;
        }
        ImVec4 getSuccessColor() const
        {
            return currentColors.success;
        }
        ImVec4 getWarningColor() const
        {
            return currentColors.warning;
        }
        ImVec4 getErrorColor() const
        {
            return currentColors.error;
        }
        ImVec4 getInfoColor() const
        {
            return currentColors.info;
        }

        // Apply theme to ImGui
        void applyToImGui();

        // Register theme change callback
        void registerThemeChangeCallback(std::function<void()> callback);

        // Save/load theme settings
        void saveThemeSettings();
        void loadThemeSettings();

        // Accent color management
        void setAccentColor(ImVec4 const& color);
        void resetAccentToThemeDefault();
        void applySystemAccentColor();
        ImVec4 getDefaultAccentForCurrentTheme() const;
        ImVec4 getSystemAccentColor() const;

        // Get themed colors for effects
        ImVec4 getWindowBackgroundColor() const
        {
            return currentColors.windowBg;
        }

        // Auto-detection functionality
        void updateAutoDetectedTheme();
        ThemeVariant getAutoDetectedTheme() const;
        void setAutoDetectionEnabled(bool enabled);
        bool isAutoDetectionEnabled() const;

    private:
        void initializeThemes();
        void notifyThemeChange();

        ThemeVariant currentVariant = ThemeVariant::Dark;
        ColorScheme currentColors;
        StyleParameters currentStyle;

        HashMap<ThemeVariant, ColorScheme> colorSchemes;
        HashMap<ThemeVariant, StyleParameters> styleParameters;
        Vector<std::function<void()>> themeChangeCallbacks;

        bool autoDetectionEnabled = false;
    };

    // Convenience functions for easy color access
    namespace Theme
    {
        inline ImVec4 GetColor(String const& colorName)
        {
            return ThemeManager::get().getColor(colorName);
        }
        inline ImU32 GetColorU32(String const& colorName)
        {
            return ThemeManager::get().getColorU32(colorName);
        }
        inline ImVec4 Accent()
        {
            return ThemeManager::get().getAccentColor();
        }
        inline ImVec4 Success()
        {
            return ThemeManager::get().getSuccessColor();
        }
        inline ImVec4 Warning()
        {
            return ThemeManager::get().getWarningColor();
        }
        inline ImVec4 Error()
        {
            return ThemeManager::get().getErrorColor();
        }
        inline ImVec4 Info()
        {
            return ThemeManager::get().getInfoColor();
        }
        inline ImVec4 WindowBackground()
        {
            return ThemeManager::get().getWindowBackgroundColor();
        }
    }
}
