#pragma once

#include "Mosaic/Core/AccentColor.hpp"
#include "Mosaic/Core/Math.hpp"
#include "Mosaic/UI/ThemeManager.hpp"

namespace Mosaic::UI::AmbientVisual
{
    /// @brief Centralized utility for workspace effects to get accent colors
    /// @details Provides consistent accent color mapping for workspace background effects,
    /// replacing the duplicated hardcoded switch statements across multiple effects
    class EffectColorUtilities final
    {
    public:
        /// @brief Get accent color for workspace effects based on mode integer
        /// @param modeInt Color mode from ImGui storage (0 = theme accent, 2-9 = fixed colors)
        /// @param fallbackAccent Default accent color to use when modeInt is 0 or 1
        /// @return ImVec4 color for use in effects rendering
        static ImVec4 getAccentColorForMode(int modeInt, ImVec4 const& fallbackAccent = ImVec4(0, 0, 0, 0))
        {
            // Mode mapping:
            // 0, 1: Use theme/system accent (fallbackAccent)
            // 2-9: Use fixed palette colors matching AccentColor enum values
            switch (modeInt)
            {
                case 2:
                    return accentColorToImVec4(AccentColor::Blue);

                case 3:
                    return accentColorToImVec4(AccentColor::Purple);

                case 4:
                    return accentColorToImVec4(AccentColor::Pink);

                case 5:
                    return accentColorToImVec4(AccentColor::Red);

                case 6:
                    return accentColorToImVec4(AccentColor::Orange);

                case 7:
                    return accentColorToImVec4(AccentColor::Yellow);

                case 8:
                    return accentColorToImVec4(AccentColor::Green);

                case 9:
                    return accentColorToImVec4(AccentColor::Gray);

                default:
                    // Mode 0, 1 or any other value: use fallback (theme accent)
                    return fallbackAccent;
            }
        }

        /// @brief Get current theme accent color as ImVec4
        /// @return Current theme accent color for use as fallback
        static ImVec4 getCurrentThemeAccent()
        {
            return ThemeManager::get().getAccentColor();
        }

    private:
        /// @brief Convert AccentColor enum to ImVec4 for rendering
        /// @param accentColor The accent color enum value
        /// @return ImVec4 representation of the color
        static ImVec4 accentColorToImVec4(AccentColor accentColor)
        {
            Math::Vector4 colorVec = AccentColorUtilities::getColor(accentColor).toVector4();
            return ImVec4(colorVec.data[0], colorVec.data[1], colorVec.data[2], colorVec.data[3]);
        }
    };
}
