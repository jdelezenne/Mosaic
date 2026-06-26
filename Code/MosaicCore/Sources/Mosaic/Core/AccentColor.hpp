#pragma once

#include "Mosaic/Core/Array.hpp"
#include "Mosaic/Core/Color.hpp"
#include "Mosaic/Core/Math.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"

namespace Mosaic
{
    /// @brief Standardized accent color presets for the Mosaic application
    /// @details Provides consistent accent color definitions across all UI components
    enum class AccentColor
    {
        System,  ///< Use operating system's accent color
        Theme,   ///< Use current theme's default accent color
        Blue,    ///< Modern blue accent
        Purple,  ///< Modern purple accent
        Pink,    ///< Modern pink accent
        Red,     ///< Modern red accent
        Orange,  ///< Modern orange accent
        Yellow,  ///< Modern yellow accent
        Green,   ///< Modern green accent
        Gray,    ///< Modern gray accent
    };

    /// @brief Centralized accent color palette with consistent definitions
    /// @details Single source of truth for all accent color values using Mosaic::Color type
    class AccentColorUtilities final
    {
    private:
        static constexpr Color BlueColor = Color(32, 130, 255);    // Modern blue
        static constexpr Color PurpleColor = Color(140, 82, 255);  // Modern purple
        static constexpr Color PinkColor = Color(255, 74, 190);    // Modern pink
        static constexpr Color RedColor = Color(255, 72, 72);      // Modern red
        static constexpr Color OrangeColor = Color(255, 154, 28);  // Modern orange
        static constexpr Color YellowColor = Color(255, 210, 0);   // Modern yellow
        static constexpr Color GreenColor = Color(70, 200, 70);    // Modern green
        static constexpr Color GrayColor = Color(160, 160, 160);   // Modern gray

    public:
        /// @brief Get the Color value for a specific accent color preset
        /// @param accentColor The accent color preset to get
        /// @return Color object for the specified preset, or Blue for invalid input
        static Color getColor(AccentColor accentColor);

        /// @brief Convert accent color enum to string representation
        /// @param accentColor The accent color preset
        /// @return String name of the accent color (lowercase)
        static String toString(AccentColor accentColor);

        /// @brief Convert string representation to accent color enum
        /// @param colorName The string name of the color (case-insensitive)
        /// @return AccentColor enum value, or Blue for invalid input
        static AccentColor fromString(String const& colorName);

        /// @brief Get display name for accent color (capitalized)
        /// @param accentColor The accent color preset
        /// @return Capitalized display name for the color
        static String getDisplayName(AccentColor accentColor);

        /// @brief Get all accent color names as strings for settings enumValues
        /// @return Vector of all accent color string names in order
        static Vector<String> getColorNames();

        /// @brief Get all available accent color values
        /// @return Array of all AccentColor enum values
        static constexpr auto getColors()
        {
            return std::to_array<AccentColor>({
                AccentColor::System,
                AccentColor::Theme,
                AccentColor::Blue,
                AccentColor::Purple,
                AccentColor::Pink,
                AccentColor::Red,
                AccentColor::Orange,
                AccentColor::Yellow,
                AccentColor::Green,
                AccentColor::Gray,
            });
        }
    };
}
