#include "Mosaic/UI/ThemeManager.hpp"
#include "Mosaic/Core/Color.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

namespace Mosaic
{
    MOSAIC_ENUM_TYPE(ThemeVariant)
    MOSAIC_ENUM_VALUE(ThemeVariant, Dark)
    MOSAIC_ENUM_VALUE(ThemeVariant, Light)
    MOSAIC_ENUM_VALUE(ThemeVariant, HighContrast)
    MOSAIC_ENUM_VALUE(ThemeVariant, DarkHighContrast)
    MOSAIC_ENUM_VALUE(ThemeVariant, LightHighContrast)
    MOSAIC_ENUM_VALUE(ThemeVariant, Custom)

    void ThemeManager::initializeThemes()
    {
        // Modern Dark Theme (default - avoids typical ImGui look)
        ColorScheme darkTheme;
        darkTheme.windowBg = ImVec4(0.12f, 0.12f, 0.14f, 1.0f);
        darkTheme.childBg = ImVec4(0.10f, 0.10f, 0.12f, 1.0f);
        darkTheme.popupBg = ImVec4(0.08f, 0.08f, 0.10f, 0.94f);
        darkTheme.frameBg = ImVec4(0.18f, 0.18f, 0.20f, 1.0f);
        darkTheme.frameBgHovered = ImVec4(0.22f, 0.22f, 0.24f, 1.0f);
        darkTheme.frameBgActive = ImVec4(0.26f, 0.26f, 0.28f, 1.0f);

        darkTheme.titleBg = ImVec4(0.08f, 0.08f, 0.10f, 1.0f);
        darkTheme.titleBgActive = ImVec4(0.15f, 0.15f, 0.17f, 1.0f);
        darkTheme.titleBgCollapsed = ImVec4(0.00f, 0.00f, 0.00f, 0.51f);
        darkTheme.menuBarBg = ImVec4(0.14f, 0.14f, 0.16f, 1.0f);

        darkTheme.button = ImVec4(0.20f, 0.20f, 0.22f, 1.0f);
        darkTheme.buttonHovered = ImVec4(0.28f, 0.28f, 0.30f, 1.0f);
        darkTheme.buttonActive = ImVec4(0.35f, 0.35f, 0.37f, 1.0f);

        darkTheme.header = ImVec4(0.22f, 0.22f, 0.24f, 1.0f);
        darkTheme.headerHovered = ImVec4(0.25f, 0.25f, 0.27f, 1.0f);
        darkTheme.headerActive = ImVec4(0.28f, 0.28f, 0.30f, 1.0f);

        darkTheme.tab = ImVec4(0.18f, 0.18f, 0.20f, 1.0f);
        darkTheme.tabHovered = ImVec4(0.22f, 0.22f, 0.24f, 1.0f);
        darkTheme.tabActive = ImVec4(0.28f, 0.28f, 0.30f, 1.0f);
        darkTheme.tabUnfocused = ImVec4(0.15f, 0.15f, 0.17f, 1.0f);
        darkTheme.tabUnfocusedActive = ImVec4(0.20f, 0.20f, 0.22f, 1.0f);

        darkTheme.text = ImVec4(0.92f, 0.92f, 0.94f, 1.0f);
        darkTheme.textDisabled = ImVec4(0.50f, 0.50f, 0.52f, 1.0f);
        darkTheme.accent = ImVec4(0.26f, 0.59f, 0.98f, 1.0f); // Modern blue
        darkTheme.success = ImVec4(0.20f, 0.80f, 0.20f, 1.0f);
        darkTheme.warning = ImVec4(1.00f, 0.60f, 0.20f, 1.0f);
        darkTheme.error = ImVec4(0.90f, 0.20f, 0.20f, 1.0f);
        darkTheme.info = ImVec4(0.40f, 0.70f, 1.00f, 1.0f);

        darkTheme.dockingPreview = darkTheme.accent;
        darkTheme.dockingEmptyBg = darkTheme.windowBg;

        // Modal dimming - dark overlay for dark themes (like VS Code)
        darkTheme.modalWindowDimBg = ImVec4(0.0f, 0.0f, 0.0f, 0.4f);

        StyleParameters darkStyle;
        darkStyle.windowRounding = 6.0f;
        darkStyle.childRounding = 4.0f;
        darkStyle.frameRounding = 4.0f;
        darkStyle.popupRounding = 4.0f;
        darkStyle.scrollbarRounding = 8.0f;
        darkStyle.grabRounding = 4.0f;
        darkStyle.tabRounding = 4.0f;
        darkStyle.windowPadding = ImVec2(6.0f, 6.0f);
        darkStyle.framePadding = ImVec2(4.0f, 3.0f);
        darkStyle.itemSpacing = ImVec2(6.0f, 10.0f);
        darkStyle.itemInnerSpacing = ImVec2(6.0f, 6.0f);
        darkStyle.windowTitleAlign = ImVec2(0.5f, 0.5f);

        colorSchemes[ThemeVariant::Dark] = darkTheme;
        styleParameters[ThemeVariant::Dark] = darkStyle;

        // Modern Light Theme
        ColorScheme lightTheme;
        lightTheme.windowBg = ImVec4(0.96f, 0.96f, 0.98f, 1.0f);
        lightTheme.childBg = ImVec4(0.94f, 0.94f, 0.96f, 1.0f);
        lightTheme.popupBg = ImVec4(0.98f, 0.98f, 1.00f, 0.94f);
        lightTheme.frameBg = ImVec4(0.90f, 0.90f, 0.92f, 1.0f);
        lightTheme.frameBgHovered = ImVec4(0.86f, 0.86f, 0.88f, 1.0f);
        lightTheme.frameBgActive = ImVec4(0.82f, 0.82f, 0.84f, 1.0f);

        lightTheme.titleBg = ImVec4(0.92f, 0.92f, 0.94f, 1.0f);
        lightTheme.titleBgActive = ImVec4(0.88f, 0.88f, 0.90f, 1.0f);
        lightTheme.titleBgCollapsed = ImVec4(0.90f, 0.90f, 0.92f, 0.51f);
        lightTheme.menuBarBg = ImVec4(0.94f, 0.94f, 0.96f, 1.0f);

        lightTheme.button = ImVec4(0.88f, 0.88f, 0.90f, 1.0f);
        lightTheme.buttonHovered = ImVec4(0.84f, 0.84f, 0.86f, 1.0f);
        lightTheme.buttonActive = ImVec4(0.80f, 0.80f, 0.82f, 1.0f);

        lightTheme.header = ImVec4(0.86f, 0.86f, 0.88f, 1.0f);
        lightTheme.headerHovered = ImVec4(0.82f, 0.82f, 0.84f, 1.0f);
        lightTheme.headerActive = ImVec4(0.78f, 0.78f, 0.80f, 1.0f);

        lightTheme.tab = ImVec4(0.88f, 0.88f, 0.90f, 1.0f);
        lightTheme.tabHovered = ImVec4(0.84f, 0.84f, 0.86f, 1.0f);
        lightTheme.tabActive = ImVec4(0.96f, 0.96f, 0.98f, 1.0f);
        lightTheme.tabUnfocused = ImVec4(0.90f, 0.90f, 0.92f, 1.0f);
        lightTheme.tabUnfocusedActive = ImVec4(0.92f, 0.92f, 0.94f, 1.0f);

        lightTheme.text = ImVec4(0.12f, 0.12f, 0.14f, 1.0f);
        lightTheme.textDisabled = ImVec4(0.50f, 0.50f, 0.52f, 1.0f);
        lightTheme.accent = ImVec4(0.26f, 0.59f, 0.98f, 1.0f);
        lightTheme.success = ImVec4(0.15f, 0.68f, 0.15f, 1.0f);
        lightTheme.warning = ImVec4(0.90f, 0.50f, 0.10f, 1.0f);
        lightTheme.error = ImVec4(0.80f, 0.15f, 0.15f, 1.0f);
        lightTheme.info = ImVec4(0.26f, 0.59f, 0.98f, 1.0f);

        lightTheme.dockingPreview = lightTheme.accent;
        lightTheme.dockingEmptyBg = lightTheme.windowBg;

        // Modal dimming - light overlay for light themes
        lightTheme.modalWindowDimBg = ImVec4(0.0f, 0.0f, 0.0f, 0.25f);

        colorSchemes[ThemeVariant::Light] = lightTheme;
        styleParameters[ThemeVariant::Light] = darkStyle; // Same style parameters

        // High Contrast Theme
        ColorScheme hcTheme;
        hcTheme.windowBg = ImVec4(0.00f, 0.00f, 0.00f, 1.0f);
        hcTheme.childBg = ImVec4(0.05f, 0.05f, 0.05f, 1.0f);
        hcTheme.popupBg = ImVec4(0.00f, 0.00f, 0.00f, 0.94f);
        hcTheme.frameBg = ImVec4(0.20f, 0.20f, 0.20f, 1.0f);
        hcTheme.frameBgHovered = ImVec4(0.40f, 0.40f, 0.40f, 1.0f);
        hcTheme.frameBgActive = ImVec4(0.60f, 0.60f, 0.60f, 1.0f);

        hcTheme.titleBg = ImVec4(0.00f, 0.00f, 0.00f, 1.0f);
        hcTheme.titleBgActive = ImVec4(0.20f, 0.20f, 0.20f, 1.0f);
        hcTheme.titleBgCollapsed = ImVec4(0.00f, 0.00f, 0.00f, 0.51f);
        hcTheme.menuBarBg = ImVec4(0.10f, 0.10f, 0.10f, 1.0f);

        hcTheme.button = ImVec4(0.30f, 0.30f, 0.30f, 1.0f);
        hcTheme.buttonHovered = ImVec4(0.50f, 0.50f, 0.50f, 1.0f);
        hcTheme.buttonActive = ImVec4(0.70f, 0.70f, 0.70f, 1.0f);

        hcTheme.header = ImVec4(0.25f, 0.25f, 0.25f, 1.0f);
        hcTheme.headerHovered = ImVec4(0.45f, 0.45f, 0.45f, 1.0f);
        hcTheme.headerActive = ImVec4(0.65f, 0.65f, 0.65f, 1.0f);

        hcTheme.tab = ImVec4(0.20f, 0.20f, 0.20f, 1.0f);
        hcTheme.tabHovered = ImVec4(0.40f, 0.40f, 0.40f, 1.0f);
        hcTheme.tabActive = ImVec4(0.60f, 0.60f, 0.60f, 1.0f);
        hcTheme.tabUnfocused = ImVec4(0.15f, 0.15f, 0.15f, 1.0f);
        hcTheme.tabUnfocusedActive = ImVec4(0.35f, 0.35f, 0.35f, 1.0f);

        hcTheme.text = ImVec4(1.00f, 1.00f, 1.00f, 1.0f);
        hcTheme.textDisabled = ImVec4(0.60f, 0.60f, 0.60f, 1.0f);
        hcTheme.accent = ImVec4(1.00f, 1.00f, 0.00f, 1.0f); // Bright yellow
        hcTheme.success = ImVec4(0.00f, 1.00f, 0.00f, 1.0f);
        hcTheme.warning = ImVec4(1.00f, 0.50f, 0.00f, 1.0f);
        hcTheme.error = ImVec4(1.00f, 0.00f, 0.00f, 1.0f);
        hcTheme.info = ImVec4(0.00f, 1.00f, 1.00f, 1.0f);

        // Docking colors
        hcTheme.dockingPreview = hcTheme.accent;
        hcTheme.dockingEmptyBg = hcTheme.windowBg;

        // Modal dimming - strong dark overlay for high contrast
        hcTheme.modalWindowDimBg = ImVec4(0.0f, 0.0f, 0.0f, 0.6f);

        StyleParameters hcStyle = darkStyle;
        hcStyle.windowRounding = 0.0f; // Sharp edges for high contrast
        hcStyle.childRounding = 0.0f;
        hcStyle.frameRounding = 0.0f;
        hcStyle.popupRounding = 0.0f;
        hcStyle.scrollbarRounding = 0.0f;
        hcStyle.grabRounding = 0.0f;
        hcStyle.tabRounding = 0.0f;
        hcStyle.windowBorderSize = 2.0f;
        hcStyle.frameBorderSize = 2.0f;

        colorSchemes[ThemeVariant::HighContrast] = hcTheme;
        styleParameters[ThemeVariant::HighContrast] = hcStyle;

        // Dark High Contrast Theme (darker than regular high contrast)
        ColorScheme darkHcTheme = hcTheme;
        darkHcTheme.windowBg = ImVec4(0.00f, 0.00f, 0.00f, 1.0f);
        darkHcTheme.childBg = ImVec4(0.02f, 0.02f, 0.02f, 1.0f);
        darkHcTheme.frameBg = ImVec4(0.10f, 0.10f, 0.10f, 1.0f);
        darkHcTheme.text = ImVec4(1.00f, 1.00f, 1.00f, 1.0f);
        darkHcTheme.accent = ImVec4(0.40f, 0.80f, 1.00f, 1.0f);

        colorSchemes[ThemeVariant::DarkHighContrast] = darkHcTheme;
        styleParameters[ThemeVariant::DarkHighContrast] = hcStyle;

        // Light High Contrast Theme
        ColorScheme lightHcTheme;
        lightHcTheme.windowBg = ImVec4(1.00f, 1.00f, 1.00f, 1.0f);
        lightHcTheme.childBg = ImVec4(0.98f, 0.98f, 0.98f, 1.0f);
        lightHcTheme.popupBg = ImVec4(1.00f, 1.00f, 1.00f, 0.94f);
        lightHcTheme.frameBg = ImVec4(0.85f, 0.85f, 0.85f, 1.0f);
        lightHcTheme.frameBgHovered = ImVec4(0.75f, 0.75f, 0.75f, 1.0f);
        lightHcTheme.frameBgActive = ImVec4(0.65f, 0.65f, 0.65f, 1.0f);

        lightHcTheme.titleBg = ImVec4(0.90f, 0.90f, 0.90f, 1.0f);
        lightHcTheme.titleBgActive = ImVec4(0.80f, 0.80f, 0.80f, 1.0f);
        lightHcTheme.titleBgCollapsed = ImVec4(0.85f, 0.85f, 0.85f, 0.51f);
        lightHcTheme.menuBarBg = ImVec4(0.95f, 0.95f, 0.95f, 1.0f);

        lightHcTheme.button = ImVec4(0.80f, 0.80f, 0.80f, 1.0f);
        lightHcTheme.buttonHovered = ImVec4(0.70f, 0.70f, 0.70f, 1.0f);
        lightHcTheme.buttonActive = ImVec4(0.60f, 0.60f, 0.60f, 1.0f);

        lightHcTheme.header = ImVec4(0.75f, 0.75f, 0.75f, 1.0f);
        lightHcTheme.headerHovered = ImVec4(0.65f, 0.65f, 0.65f, 1.0f);
        lightHcTheme.headerActive = ImVec4(0.55f, 0.55f, 0.55f, 1.0f);

        lightHcTheme.tab = ImVec4(0.85f, 0.85f, 0.85f, 1.0f);
        lightHcTheme.tabHovered = ImVec4(0.75f, 0.75f, 0.75f, 1.0f);
        lightHcTheme.tabActive = ImVec4(1.00f, 1.00f, 1.00f, 1.0f);
        lightHcTheme.tabUnfocused = ImVec4(0.90f, 0.90f, 0.90f, 1.0f);
        lightHcTheme.tabUnfocusedActive = ImVec4(0.95f, 0.95f, 0.95f, 1.0f);

        lightHcTheme.text = ImVec4(0.00f, 0.00f, 0.00f, 1.0f);
        lightHcTheme.textDisabled = ImVec4(0.50f, 0.50f, 0.50f, 1.0f);
        lightHcTheme.accent = ImVec4(0.00f, 0.40f, 0.80f, 1.0f);
        lightHcTheme.success = ImVec4(0.00f, 0.60f, 0.00f, 1.0f);
        lightHcTheme.warning = ImVec4(0.80f, 0.40f, 0.00f, 1.0f);
        lightHcTheme.error = ImVec4(0.80f, 0.00f, 0.00f, 1.0f);
        lightHcTheme.info = ImVec4(0.00f, 0.40f, 0.80f, 1.0f);

        lightHcTheme.dockingPreview = lightHcTheme.accent;
        lightHcTheme.dockingEmptyBg = lightHcTheme.windowBg;
        lightHcTheme.modalWindowDimBg = ImVec4(0.0f, 0.0f, 0.0f, 0.5f);

        // Set high contrast borders
        lightHcTheme.border = ImVec4(0.00f, 0.00f, 0.00f, 1.0f);
        lightHcTheme.borderShadow = ImVec4(0.00f, 0.00f, 0.00f, 0.5f);

        colorSchemes[ThemeVariant::LightHighContrast] = lightHcTheme;
        styleParameters[ThemeVariant::LightHighContrast] = hcStyle;

        // Initialize with dark theme
        currentColors = colorSchemes[ThemeVariant::Dark];
        currentStyle = styleParameters[ThemeVariant::Dark];
    }

    void ThemeManager::setTheme(ThemeVariant variant)
    {
        if (colorSchemes.isEmpty())
        {
            initializeThemes();
        }

        currentVariant = variant;
        if (variant != ThemeVariant::Custom)
        {
            currentColors = colorSchemes[variant];
            currentStyle = styleParameters[variant];
        }

        applyToImGui();
        notifyThemeChange();
    }

    void ThemeManager::setCustomTheme(const ColorScheme& colors, const StyleParameters& style)
    {
        currentVariant = ThemeVariant::Custom;
        currentColors = colors;
        currentStyle = style;

        applyToImGui();
        notifyThemeChange();
    }

    ImVec4 ThemeManager::getColor(String const& colorName) const
    {
        // Map color names to actual colors
        if (colorName == "accent")
            return currentColors.accent;
        if (colorName == "success")
            return currentColors.success;
        if (colorName == "warning")
            return currentColors.warning;
        if (colorName == "error")
            return currentColors.error;
        if (colorName == "info")
            return currentColors.info;
        if (colorName == "text")
            return currentColors.text;
        if (colorName == "textDisabled")
            return currentColors.textDisabled;
        if (colorName == "windowBg")
            return currentColors.windowBg;
        if (colorName == "frameBg")
            return currentColors.frameBg;
        if (colorName == "button")
            return currentColors.button;
        if (colorName == "buttonHovered")
            return currentColors.buttonHovered;
        if (colorName == "buttonActive")
            return currentColors.buttonActive;
        if (colorName == "header")
            return currentColors.header;
        if (colorName == "headerHovered")
            return currentColors.headerHovered;
        if (colorName == "headerActive")
            return currentColors.headerActive;

        // Default to text color if not found
        return currentColors.text;
    }

    ImU32 ThemeManager::getColorU32(String const& colorName) const
    {
        return ImGui::ColorConvertFloat4ToU32(getColor(colorName));
    }

    void ThemeManager::setAccentColor(ImVec4 const& color)
    {
        currentColors.accent = color;
        currentColors.dockingPreview = color; // Also update docking preview to match accent
        applyToImGui();
        notifyThemeChange();
    }

    void ThemeManager::resetAccentToThemeDefault()
    {
        if (colorSchemes.isEmpty())
        {
            initializeThemes();
        }

        if (colorSchemes.find(currentVariant) != colorSchemes.end())
        {
            currentColors.accent = colorSchemes[currentVariant].accent;
            currentColors.dockingPreview = colorSchemes[currentVariant].dockingPreview;
            applyToImGui();
            notifyThemeChange();
        }
    }

    ImVec4 ThemeManager::getDefaultAccentForCurrentTheme() const
    {
        if (colorSchemes.isEmpty())
        {
            const_cast<ThemeManager*>(this)->initializeThemes();
        }

        auto it = colorSchemes.find(currentVariant);
        if (it != colorSchemes.end())
        {
            return it->second.accent;
        }

        // Fallback to current accent
        return currentColors.accent;
    }

    void ThemeManager::applySystemAccentColor()
    {
        ImVec4 systemAccent = getSystemAccentColor();
        currentColors.accent = systemAccent;
        currentColors.dockingPreview = systemAccent; // Also update docking preview to match accent
        applyToImGui();
        notifyThemeChange();
    }

    ImVec4 ThemeManager::getSystemAccentColor() const
    {
        auto* systemService = ServiceContainer::get().tryGetService<SystemService>();
        if (systemService)
        {
            Color accentColor = systemService->getSystemAccentColor();
            Math::Vector4 rgba = accentColor.toRgba();
            return ImVec4(rgba.data[0], rgba.data[1], rgba.data[2], rgba.data[3]);
        }

        // Fallback to theme default if service not available
        return getDefaultAccentForCurrentTheme();
    }

    void ThemeManager::applyToImGui()
    {
        if (colorSchemes.isEmpty())
        {
            initializeThemes();
        }

        ImGuiStyle& style = ImGui::getStyle();

        // Apply colors
        auto applyColor = [&](ImGui::Color colorId, ImVec4 const& colorValue)
        {
            style.Colors[static_cast<int>(colorId)] = colorValue;
        };

        applyColor(ImGui::Color::Text, currentColors.text);
        applyColor(ImGui::Color::TextDisabled, currentColors.textDisabled);
        applyColor(ImGui::Color::WindowBg, currentColors.windowBg);
        applyColor(ImGui::Color::ChildBg, currentColors.childBg);
        applyColor(ImGui::Color::PopupBg, currentColors.popupBg);
        applyColor(ImGui::Color::Border, currentColors.border);
        applyColor(ImGui::Color::BorderShadow, currentColors.borderShadow);
        applyColor(ImGui::Color::FrameBg, currentColors.frameBg);
        applyColor(ImGui::Color::FrameBgHovered, currentColors.frameBgHovered);
        applyColor(ImGui::Color::FrameBgActive, currentColors.frameBgActive);
        applyColor(ImGui::Color::TitleBg, currentColors.titleBg);
        applyColor(ImGui::Color::TitleBgActive, currentColors.titleBgActive);
        applyColor(ImGui::Color::TitleBgCollapsed, currentColors.titleBgCollapsed);
        applyColor(ImGui::Color::MenuBarBg, currentColors.menuBarBg);
        applyColor(ImGui::Color::ScrollbarBg, currentColors.scrollbarBg);
        applyColor(ImGui::Color::ScrollbarGrab, currentColors.scrollbarGrab);
        applyColor(ImGui::Color::ScrollbarGrabHovered, currentColors.scrollbarGrabHovered);
        applyColor(ImGui::Color::ScrollbarGrabActive, currentColors.scrollbarGrabActive);
        applyColor(ImGui::Color::CheckMark, currentColors.checkMark);
        applyColor(ImGui::Color::SliderGrab, currentColors.sliderGrab);
        applyColor(ImGui::Color::SliderGrabActive, currentColors.sliderGrabActive);
        applyColor(ImGui::Color::Button, currentColors.button);
        applyColor(ImGui::Color::ButtonHovered, currentColors.buttonHovered);
        applyColor(ImGui::Color::ButtonActive, currentColors.buttonActive);
        applyColor(ImGui::Color::Header, currentColors.header);
        applyColor(ImGui::Color::HeaderHovered, currentColors.headerHovered);
        applyColor(ImGui::Color::HeaderActive, currentColors.headerActive);
        applyColor(ImGui::Color::Separator, currentColors.separator);
        applyColor(ImGui::Color::SeparatorHovered, currentColors.separatorHovered);
        applyColor(ImGui::Color::SeparatorActive, currentColors.separatorActive);
        applyColor(ImGui::Color::ResizeGrip, currentColors.resizeGrip);
        applyColor(ImGui::Color::ResizeGripHovered, currentColors.resizeGripHovered);
        applyColor(ImGui::Color::ResizeGripActive, currentColors.resizeGripActive);
        applyColor(ImGui::Color::Tab, currentColors.tab);
        applyColor(ImGui::Color::TabHovered, currentColors.tabHovered);
        applyColor(ImGui::Color::TabActive, currentColors.tabActive);
        applyColor(ImGui::Color::TabUnfocused, currentColors.tabUnfocused);
        applyColor(ImGui::Color::TabUnfocusedActive, currentColors.tabUnfocusedActive);
        applyColor(ImGui::Color::DockingPreview, currentColors.dockingPreview);
        applyColor(ImGui::Color::DockingEmptyBg, currentColors.dockingEmptyBg);
        applyColor(ImGui::Color::PlotLines, currentColors.accent);
        applyColor(ImGui::Color::PlotLinesHovered, currentColors.accent);
        applyColor(ImGui::Color::PlotHistogram, currentColors.accent);
        applyColor(ImGui::Color::PlotHistogramHovered, currentColors.accent);
        applyColor(ImGui::Color::TableHeaderBg, currentColors.header);
        applyColor(ImGui::Color::TableBorderStrong, currentColors.border);
        applyColor(ImGui::Color::TableBorderLight, currentColors.separator);
        applyColor(ImGui::Color::TableRowBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));

        // Make alternating row background slightly darker in dark theme to better contrast with selection color
        ImVec4 tableRowBgAlt = currentColors.frameBg;
        if (currentVariant == ThemeVariant::Dark)
        {
            ImVec4 const bg = currentColors.windowBg;
            tableRowBgAlt = ImVec4(bg.x + 0.02f, bg.y + 0.02f, bg.z + 0.02f, 1.0f);
        }

        applyColor(ImGui::Color::TableRowBgAlt, tableRowBgAlt);
        applyColor(ImGui::Color::TextSelectedBg, currentColors.textSelectedBg);
        applyColor(ImGui::Color::DragDropTarget, currentColors.accent);
        applyColor(ImGui::Color::NavHighlight, currentColors.navHighlight);
        applyColor(ImGui::Color::NavWindowingHighlight, currentColors.navWindowingHighlight);
        applyColor(ImGui::Color::NavWindowingDimBg, currentColors.navWindowingDimBg);
        applyColor(ImGui::Color::ModalWindowDimBg, currentColors.modalWindowDimBg);

        // Apply style parameters
        style.WindowRounding = currentStyle.windowRounding;
        style.ChildRounding = currentStyle.childRounding;
        style.FrameRounding = currentStyle.frameRounding;
        style.PopupRounding = currentStyle.popupRounding;
        style.ScrollbarRounding = currentStyle.scrollbarRounding;
        style.GrabRounding = currentStyle.grabRounding;
        style.LogSliderDeadzone = currentStyle.logSliderDeadzone;
        style.TabRounding = currentStyle.tabRounding;

        style.WindowBorderSize = currentStyle.windowBorderSize;
        style.ChildBorderSize = currentStyle.childBorderSize;
        style.PopupBorderSize = currentStyle.popupBorderSize;
        style.FrameBorderSize = currentStyle.frameBorderSize;
        style.TabBorderSize = currentStyle.tabBorderSize;

        style.WindowPadding = currentStyle.windowPadding;
        style.FramePadding = currentStyle.framePadding;
        style.CellPadding = currentStyle.cellPadding;
        style.ItemSpacing = currentStyle.itemSpacing;
        style.ItemInnerSpacing = currentStyle.itemInnerSpacing;
        style.TouchExtraPadding = currentStyle.touchExtraPadding;
        style.IndentSpacing = currentStyle.indentSpacing;
        style.ColumnsMinSpacing = currentStyle.columnsMinSpacing;
        style.ScrollbarSize = currentStyle.scrollbarSize;
        style.GrabMinSize = currentStyle.grabMinSize;

        style.Alpha = currentStyle.alpha;
        style.DisabledAlpha = currentStyle.disabledAlpha;
        style.WindowTitleAlign = currentStyle.windowTitleAlign;
        style.WindowMenuButtonPosition = ImGuiDir_None;
        style.ColorButtonPosition = ImGuiDir_Right;
        style.ButtonTextAlign = currentStyle.buttonTextAlign;
        style.SelectableTextAlign = currentStyle.selectableTextAlign;
        style.DisplayWindowPadding = currentStyle.displayWindowPadding;
        style.DisplaySafeAreaPadding = currentStyle.displaySafeAreaPadding;
    }

    void ThemeManager::registerThemeChangeCallback(std::function<void()> callback)
    {
        themeChangeCallbacks.append(callback);
    }

    void ThemeManager::notifyThemeChange()
    {
        for (auto& callback : themeChangeCallbacks)
        {
            callback();
        }
    }

    void ThemeManager::saveThemeSettings()
    {
        // TODO: Implement saving to settings file
        // This would integrate with your existing settings system
    }

    void ThemeManager::loadThemeSettings()
    {
        // TODO: Implement loading from settings file
        // This would integrate with your existing settings system
    }

    void ThemeManager::updateAutoDetectedTheme()
    {
        if (!autoDetectionEnabled)
        {
            return;
        }

        ThemeVariant detectedTheme = getAutoDetectedTheme();
        if (detectedTheme != currentVariant)
        {
            setTheme(detectedTheme);
        }
    }

    ThemeVariant ThemeManager::getAutoDetectedTheme() const
    {
        auto* systemService = ServiceContainer::get().tryGetService<SystemService>();
        if (systemService)
        {
            SystemService::ColorScheme systemScheme = systemService->getSystemColorScheme();
            bool highContrast = systemService->isSystemHighContrastEnabled();

            if (highContrast)
            {
                return (systemScheme == SystemService::ColorScheme::Dark) ? ThemeVariant::DarkHighContrast : ThemeVariant::LightHighContrast;
            }
            else
            {
                return (systemScheme == SystemService::ColorScheme::Dark) ? ThemeVariant::Dark : ThemeVariant::Light;
            }
        }

        return ThemeVariant::Dark;
    }

    void ThemeManager::setAutoDetectionEnabled(bool enabled)
    {
        autoDetectionEnabled = enabled;

        if (enabled)
        {
            updateAutoDetectedTheme();
        }
    }

    bool ThemeManager::isAutoDetectionEnabled() const
    {
        return autoDetectionEnabled;
    }
}
