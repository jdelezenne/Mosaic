#pragma once

#include "Mosaic/Core/Color.hpp"
#include "Mosaic/Core/Common.hpp"
#include "Mosaic/Core/HashMap.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"

#include <optional>

namespace Mosaic
{
    /// @brief Color name lookup system for CSS Color Module Level 3 SVG colors
    /// @details Provides case-insensitive lookup of color names to Mosaic::Color values
    class ColorNames final
    {
    public:
        /// @brief Get color by name (case-insensitive)
        /// @param colorName The color name (e.g., "aliceblue", "CornflowerBlue", "CRIMSON")
        /// @return Color as Mosaic::Color, or empty optional if not found
        static Optional<Mosaic::Color> getColor(String const& colorName);

        /// @brief Check if a color name exists (case-insensitive)
        /// @param colorName The color name to check
        /// @return True if the color name is valid
        static bool hasColor(String const& colorName);

        /// @brief Get all available color names
        /// @return Vector of all supported color names (in lowercase)
        static Vector<String> getAllColorNames();

    private:
        using ColorMap = HashMap<String, Mosaic::Color>;

        /// @brief Get the singleton color lookup map
        /// @return Reference to the color name map
        static ColorMap const& getColorMap();

        /// @brief Convert string to lowercase for case-insensitive lookup
        /// @param str Input string
        /// @return Lowercase version of the string
        static String toLowercase(String const& str);

        MOSAIC_STATIC_CLASS(ColorNames)
    };
}
