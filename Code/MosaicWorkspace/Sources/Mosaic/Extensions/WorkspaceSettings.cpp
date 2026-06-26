#include "Mosaic/Extensions/WorkspaceModule.hpp"

#include "Mosaic/Core/AccentColor.hpp"
#include "Mosaic/Extensions/Extension.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Providers/SettingsProvider.hpp"
#include "Mosaic/Services/SettingsService.hpp"

namespace Mosaic
{
    void WorkspaceModule::initializeSettings()
    {
        auto settingsService = MOSAIC_SERVICE(SettingsService);
        auto providerService = MOSAIC_SERVICE(ProviderService);

        settingsService->registerSetting("account/userKey");
        settingsService->registerSetting("account/username");
        settingsService->registerSetting("account/email");

        Vector<SettingsCategory> categories;

        SettingsCategory appearanceCategory = {
            .id = "appearance",
            .name = "Appearance",
            .description = "Theme and visual appearance settings",
        };

        // 1. Base setting - no dependencies
        appearanceCategory.settings.append({
            .id = "ui/autoDetectColorScheme",
            .name = "Auto Detect Color Scheme",
            .description = "Automatically select a color theme based on the system color mode",
            .type = SettingType::Boolean,
            .defaultValue = "false",
            .header = "Visual Theme",
            .rendererId = "ui.conditionalTheme",
        });

        // 2. Manual theme - depends on autoDetectColorScheme=false
        appearanceCategory.settings.append({
            .id = "ui/theme",
            .name = "Theme",
            .description = "Choose the visual theme for the application",
            .type = SettingType::Enum,
            .defaultValue = "Dark",
            .enumValues = {"Dark", "Light", "High Contrast"},
            .header = "Visual Theme",
            .dependsOn = "ui/autoDetectColorScheme",
            .dependsOnValue = "false",
            .rendererId = "ui.conditionalTheme",
        });

        // 3. High contrast toggle - depends on autoDetectColorScheme=true
        appearanceCategory.settings.append({
            .id = "ui/autoDetectHighContrast",
            .name = "Auto Detect High Contrast",
            .description = "Automatically change to high contrast theme if the system is using a high contrast theme",
            .type = SettingType::Boolean,
            .defaultValue = "false",
            .header = "Visual Theme",
            .dependsOn = "ui/autoDetectColorScheme",
            .dependsOnValue = "true",
            .rendererId = "ui.conditionalTheme",
        });

        // 4. Dark color theme - always visible when auto-detect color scheme is on
        appearanceCategory.settings.append({
            .id = "ui/darkColorTheme",
            .name = "Dark Color Theme",
            .description = "Specifies the color theme when system color mode is dark",
            .type = SettingType::Enum,
            .defaultValue = "Dark",
            .enumValues = {"Dark", "High Contrast", "Dark High Contrast"},
            .header = "Visual Theme",
            .dependsOn = "ui/autoDetectColorScheme",
            .dependsOnValue = "true",
            .rendererId = "ui.conditionalTheme",
        });

        // 5. Light color theme - always visible when auto-detect color scheme is on
        appearanceCategory.settings.append({
            .id = "ui/lightColorTheme",
            .name = "Light Color Theme",
            .description = "Specifies the color theme when system color mode is light",
            .type = SettingType::Enum,
            .defaultValue = "Light",
            .enumValues = {"Light", "High Contrast", "Light High Contrast"},
            .header = "Visual Theme",
            .dependsOn = "ui/autoDetectColorScheme",
            .dependsOnValue = "true",
            .rendererId = "ui.conditionalTheme",
        });

        // 6. Dark high contrast theme - depends on autoDetectHighContrast=true
        appearanceCategory.settings.append({
            .id = "ui/darkHighContrast",
            .name = "Dark High Contrast",
            .description = "Specifies the color theme when system color mode is dark and high contrast mode is enabled",
            .type = SettingType::Enum,
            .defaultValue = "Dark High Contrast",
            .enumValues = {"Dark", "Dark High Contrast", "High Contrast"},
            .header = "Visual Theme",
            .dependsOn = "ui/autoDetectHighContrast",
            .dependsOnValue = "true",
            .rendererId = "ui.conditionalTheme",
        });

        // 7. Light high contrast theme - depends on autoDetectHighContrast=true
        appearanceCategory.settings.append({
            .id = "ui/lightHighContrast",
            .name = "Light High Contrast",
            .description = "Specifies the color theme when system color mode is light and high contrast mode is enabled",
            .type = SettingType::Enum,
            .defaultValue = "Light High Contrast",
            .enumValues = {"Light", "Light High Contrast", "High Contrast"},
            .header = "Visual Theme",
            .dependsOn = "ui/autoDetectHighContrast",
            .dependsOnValue = "true",
            .rendererId = "ui.conditionalTheme",
        });

        appearanceCategory.settings.append({
            .id = "ui/accentColor",
            .name = "Accent Color",
            .description = "Choose the accent color",
            .type = SettingType::Enum,
            .defaultValue = "system",
            .enumValues = Mosaic::AccentColorUtilities::getColorNames(),
            .rendererId = "ui.accentColorPalette",
            .header = "Visual Theme",
        });

        categories.append(appearanceCategory);

        SettingsCategory generalCategory = {
            .id = "general",
            .name = "General",
            .description = "General application settings",
        };

        generalCategory.settings.append({
            .id = "ui/showMenuBar",
            .name = "Show Menu Bar",
            .description = "Show the application menu bar",
            .type = SettingType::Boolean,
            .defaultValue = "true",
            .section = "User Interface",
        });

        generalCategory.settings.append({
            .id = "ui/showToolBar",
            .name = "Show Tool Bar",
            .description = "Show the application tool bar",
            .type = SettingType::Boolean,
            .defaultValue = "true",
            .section = "User Interface",
        });

        generalCategory.settings.append({
            .id = "ui/showStatusBar",
            .name = "Show Status Bar",
            .description = "Show the application status bar",
            .type = SettingType::Boolean,
            .defaultValue = "true",
            .section = "User Interface",
        });

        generalCategory.settings.append({
            .id = "ui/showTitleBar",
            .name = "Show Title Bar",
            .description = "Show the window title bar",
            .type = SettingType::Boolean,
            .defaultValue = "true",
            .section = "User Interface",
        });

        generalCategory.settings.append({
            .id = "ui/showSplashWindow",
            .name = "Show Splash Screen",
            .description = "Show splash screen during application startup (requires restart)",
            .type = SettingType::Boolean,
            .defaultValue = "true",
            .section = "User Interface",
        });

        // Menu behavior settings
        generalCategory.settings.append({
            .id = "ui/menuHoverToOpen",
            .name = "Open menus on hover",
            .description = "Open menu items when hovering over them (like Blender)",
            .type = SettingType::Boolean,
            .defaultValue = "false",
            .section = "Menu Behavior",
        });

        generalCategory.settings.append({
            .id = "ui/menuHoverDelay",
            .name = "Menu hover delay (ms)",
            .description = "Delay in milliseconds before opening menus on hover",
            .type = SettingType::Integer,
            .defaultValue = "300",
            .section = "Menu Behavior",
        });

        generalCategory.settings.append({
            .id = "ui/commandPalette/position",
            .name = "Command Palette Position",
            .description = "Position of the command palette when opened",
            .type = SettingType::Enum,
            .defaultValue = "top",
            .enumValues = {"top", "center"},
            .enumLabels = {"Top", "Center"},
            .section = "User Interface",
        });

        generalCategory.settings.append({
            .id = "ui/commandPalette/maxItems",
            .name = "Command Palette Max Items",
            .description = "Maximum number of items to display in the command palette",
            .type = SettingType::Integer,
            .defaultValue = "16",
            .section = "User Interface",
        });

        generalCategory.settings.append({
            .id = "ui/confirmOnQuit",
            .name = "Confirm before quitting",
            .description = "Show a confirmation dialog when attempting to exit the application",
            .type = SettingType::Boolean,
            .defaultValue = "true",
            .section = "Confirmation",
        });

        categories.append(generalCategory);

        auto settingsProvider = std::make_unique<SettingsProvider>(std::move(categories));
        providerService->registerProvider(this, std::move(settingsProvider));
    }
}
