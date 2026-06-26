#include "Mosaic/Core/AccentColor.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/UI/SettingsRendererRegistry.hpp"
#include "Mosaic/UI/ThemeManager.hpp"

namespace Mosaic
{
    static void applyThemeFromSettings();

    // Helper: Convert AccentColor to ImU32 for ImGui rendering
    static ImU32 accentColorToImU32(AccentColor accentColor)
    {
        Color color = AccentColorUtilities::getColor(accentColor);
        return IM_COL32(color.red, color.green, color.blue, color.alpha);
    }

    // Helper: Convert AccentColor to ImVec4 for ImGui rendering
    static ImVec4 accentColorToImVec4(AccentColor accentColor)
    {
        Math::Vector4 vec = AccentColorUtilities::getColor(accentColor).toVector4();
        return ImVec4(vec.data[0], vec.data[1], vec.data[2], vec.data[3]);
    }

    // Helper: draw a round color swatch; if selected, draw an outline
    static bool drawColorSwatch(ImU32 fillColor, bool selected, StringView id, ImVec2 const& size)
    {
        ImGui::pushID(id);
        ImVec2 const cursor = ImGui::GetCursorScreenPos();
        ImVec2 const center = ImVec2(cursor.x + size.x * 0.5f, cursor.y + size.y * 0.5f);
        float const radius = std::min(size.x, size.y) * 0.5f;

        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddCircleFilled(center, radius, fillColor, 48);
        if (selected)
        {
            dl->AddCircle(center, radius + 1.5f, IM_COL32(255, 255, 255, 230), 48, 2.0f);
        }

        ImGui::invisibleButton("##swatch", size);
        bool const clicked = ImGui::isItemClicked();
        ImGui::popID();
        return clicked;
    }

    // Helper: draw a multicolor swatch (rainbow wheel approximation)
    static bool drawMulticolorSwatch(bool selected, char const* id, ImVec2 const& size)
    {
        ImGui::pushID(id);
        ImVec2 const cursor = ImGui::GetCursorScreenPos();
        ImVec2 const center = ImVec2(cursor.x + size.x * 0.5f, cursor.y + size.y * 0.5f);
        float const radius = std::min(size.x, size.y) * 0.5f;
        ImDrawList* dl = ImGui::GetWindowDrawList();

        // Draw ring with several segments using centralized accent colors
        ImU32 const colors[] = {
            accentColorToImU32(AccentColor::Red),
            accentColorToImU32(AccentColor::Orange),
            accentColorToImU32(AccentColor::Yellow),
            accentColorToImU32(AccentColor::Green),
            accentColorToImU32(AccentColor::Blue),
            accentColorToImU32(AccentColor::Purple),
            accentColorToImU32(AccentColor::Pink),
        };

        int const segments = 64;
        for (int i = 0; i < segments; ++i)
        {
            float const a0 = (i + 0) * (2.0f * IM_PI / segments);
            float const a1 = (i + 1) * (2.0f * IM_PI / segments);
            int const ci = (i * (int)(sizeof(colors) / sizeof(colors[0]))) / segments;
            ImU32 const col = colors[ci];
            dl->PathClear();
            dl->PathArcTo(center, radius, a0, a1, 2);
            dl->PathArcTo(center, radius * 0.55f, a1, a0, 2);
            dl->PathFillConvex(col);
        }

        // White center dot
        dl->AddCircleFilled(center, radius * 0.22f, IM_COL32(255, 255, 255, 255), 24);
        if (selected)
        {
            dl->AddCircle(center, radius + 1.5f, IM_COL32(255, 255, 255, 230), 48, 2.0f);
        }

        ImGui::invisibleButton("##swatch_multi", size);
        bool const clicked = ImGui::isItemClicked();
        ImGui::popID();
        return clicked;
    }

    static bool renderAuroraColorPalette(SettingDefinition const& def, SettingRenderContext const& ctx)
    {
        String const settingValue = Mosaic::getService<SettingsService>().get<String>(ctx.settingPath);
        String newValue = settingValue;
        bool changed = false;

        // Header
        ImGui::text("Accent Color");
        ImGui::dummy(ImVec2(0, 4));

        // Layout: system, theme, blue, purple, pink, red, orange, yellow, green, gray
        ImVec2 const swatchSize(26.0f, 26.0f);

        // Slight right offset for the row
        ImGui::Indent(12.0f);

        ImVec2 const rowTop = ImGui::GetCursorScreenPos();
        ImVec2 activeCenter = rowTop;
        bool haveActive = false;
        auto setActiveFromLastItem = [&](StringView labelValue)
        {
            if (newValue == labelValue)
            {
                ImVec2 min = ImGui::GetItemRectMin();
                ImVec2 max = ImGui::GetItemRectMax();
                activeCenter = ImVec2((min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f);
                haveActive = true;
            }
        };

        auto swatch = [&](StringView value, ImU32 color)
        {
            bool const isSelected = (newValue == value);
            bool const clicked = drawColorSwatch(color, isSelected, value, swatchSize);
            if (clicked)
            {
                newValue = value;
            }
            setActiveFromLastItem(value);
        };

        // System multicolor icon (macOS-style)
        {
            bool const isSelected = (newValue == "system");
            bool const clicked = drawMulticolorSwatch(isSelected, "system", swatchSize);
            if (clicked)
            {
                newValue = "system";
            }
            setActiveFromLastItem("system");
        }
        ImGui::sameLine();

        // Theme color (current theme's default accent)
        {
            ImU32 themeAccent = ImGui::ColorConvertFloat4ToU32(ThemeManager::get().getDefaultAccentForCurrentTheme());
            bool const isSelected = (newValue == "theme");
            bool const clicked = drawColorSwatch(themeAccent, isSelected, "theme", swatchSize);
            if (clicked)
            {
                newValue = "theme";
            }
            setActiveFromLastItem("theme");
        }
        ImGui::sameLine();

        // Render color swatches using centralized color definitions
        for (AccentColor color : AccentColorUtilities::getColors())
        {
            // Skip system and theme colors as they're handled separately above
            if (color == AccentColor::System || color == AccentColor::Theme)
            {
                continue;
            }

            String colorName = AccentColorUtilities::toString(color);
            ImU32 colorValue = accentColorToImU32(color);
            swatch(colorName, colorValue);

            // Add spacing between swatches except for the last one
            if (color != AccentColor::Gray)
            {
                ImGui::sameLine();
            }
        }

        // Label under the active color chip
        ImGui::Unindent(12.0f);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        AccentColor currentAccentColor = AccentColorUtilities::fromString(newValue);
        String displayName = AccentColorUtilities::getDisplayName(currentAccentColor);
        const char* activeName = displayName.asPointer();

        if (haveActive && activeName != nullptr)
        {
            ImVec2 const labelSize = ImGui::measureText(activeName);
            float const y = rowTop.y + swatchSize.y + 6.0f;
            ImVec2 const pos(activeCenter.x - labelSize.x * 0.5f, y);
            dl->AddText(pos, ImGui::getColorU32(ImGui::Color::TextDisabled), activeName);
            // Reserve vertical space for the label
            ImGui::dummy(ImVec2(0, 6.0f + ImGui::GetTextLineHeight()));
        }
        else
        {
            ImGui::dummy(ImVec2(0, 6.0f));
        }

        if (newValue != settingValue)
        {
            Mosaic::getService<SettingsService>().set<String>(ctx.settingPath, String(newValue));

            // Apply accent color change immediately
            if (newValue == "system")
            {
                // Use system accent color from OS
                ThemeManager::get().applySystemAccentColor();
            }
            else if (newValue == "theme")
            {
                // Use theme's own defined accent color
                ThemeManager::get().resetAccentToThemeDefault();
            }
            else
            {
                // Use specific color from centralized palette
                AccentColor selectedColor = AccentColorUtilities::fromString(newValue);

                // For system and theme, fall back to default behavior
                if (selectedColor == AccentColor::System || selectedColor == AccentColor::Theme)
                {
                    ThemeManager::get().resetAccentToThemeDefault();
                    return true;
                }

                ImVec4 accentColor = accentColorToImVec4(selectedColor);
                ThemeManager::get().setAccentColor(accentColor);
            }

            return true;
        }
        return changed;
    }

    static bool renderConditionalTheme(SettingDefinition const& def, SettingRenderContext const& ctx)
    {
        auto& settingsService = Mosaic::getService<SettingsService>();

        // Handle different setting types
        if (def.type == SettingType::Boolean)
        {
            // Handle boolean settings (like autoDetectHighContrast)
            bool value = settingsService.get<bool>(ctx.settingPath);
            if (ImGui::checkbox(def.name, &value))
            {
                settingsService.set<bool>(ctx.settingPath, value);

                // Apply theme change immediately for all theme-related settings
                applyThemeFromSettings();

                return true;
            }
        }
        else if (def.type == SettingType::Enum)
        {
            // Handle enum settings (theme selections)
            String const settingValue = settingsService.get<String>(ctx.settingPath);

            // Create a combo box for the enum values
            if (ImGui::beginCombo(def.name, settingValue))
            {
                for (String const& value : def.enumValues)
                {
                    bool const isSelected = (settingValue == StringView(value));

                    if (ImGui::selectable(value, isSelected))
                    {
                        settingsService.set<String>(ctx.settingPath, value);

                        // Apply theme change immediately for all theme-related settings
                        applyThemeFromSettings();

                        ImGui::endCombo();
                        return true;
                    }

                    if (isSelected)
                    {
                        ImGui::setItemDefaultFocus();
                    }
                }
                ImGui::endCombo();
            }
        }

        return false;
    }

    static void applyThemeFromSettings()
    {
        auto& settingsService = Mosaic::getService<SettingsService>();
        bool const autoDetectHighContrast = settingsService.get<bool>("ui/autoDetectHighContrast");
        bool const autoDetectColorScheme = settingsService.get<bool>("ui/autoDetectColorScheme");

        ThemeVariant themeToApply = ThemeVariant::Dark; // Default

        if (autoDetectColorScheme)
        {
            // Enable auto-detection in ThemeManager
            ThemeManager::get().setAutoDetectionEnabled(true);

            // Get the auto-detected theme
            themeToApply = ThemeManager::get().getAutoDetectedTheme();

            // If high contrast auto-detection is disabled, use the manual high contrast settings
            if (!autoDetectHighContrast)
            {
                auto* systemService = tryGetService<SystemService>();

                if (systemService)
                {
                    SystemService::ColorScheme systemScheme = systemService->getSystemColorScheme();

                    if (systemScheme == SystemService::ColorScheme::Dark)
                    {
                        String darkTheme = settingsService.get<String>("ui/darkColorTheme");

                        if (darkTheme == "Dark")
                            themeToApply = ThemeVariant::Dark;
                        else if (darkTheme == "High Contrast")
                            themeToApply = ThemeVariant::HighContrast;
                        else if (darkTheme == "Dark High Contrast")
                            themeToApply = ThemeVariant::DarkHighContrast;
                    }
                    else
                    {
                        String lightTheme = settingsService.get<String>("ui/lightColorTheme");

                        if (lightTheme == "Light")
                            themeToApply = ThemeVariant::Light;
                        else if (lightTheme == "High Contrast")
                            themeToApply = ThemeVariant::HighContrast;
                        else if (lightTheme == "Light High Contrast")
                            themeToApply = ThemeVariant::LightHighContrast;
                    }
                }
            }
        }
        else
        {
            // Disable auto-detection and use manual theme
            ThemeManager::get().setAutoDetectionEnabled(false);

            String manualTheme = settingsService.get<String>("ui/theme");
            if (manualTheme == "Dark")
                themeToApply = ThemeVariant::Dark;
            else if (manualTheme == "Light")
                themeToApply = ThemeVariant::Light;
            else if (manualTheme == "High Contrast")
                themeToApply = ThemeVariant::HighContrast;
        }

        ThemeManager::get().setTheme(themeToApply);
    }

    // Static registration
    struct SettingsRendererRegistration
    {
        SettingsRendererRegistration()
        {
            SettingsRendererRegistry::get().registerRenderer("ui.accentColorPalette", renderAuroraColorPalette);
            SettingsRendererRegistry::get().registerRenderer("ui.conditionalTheme", renderConditionalTheme);
        }
    } s_settingsRendererRegistration;
}
