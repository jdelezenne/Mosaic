#pragma once

#include "Mosaic/Core/Color.hpp"
#include "Mosaic/Core/Foundation.hpp"

namespace Mosaic
{
    /// @brief Convert Mosaic::Color to Math::Vector4 (RGBA) for Scene Data
    /// @param color Source color with exact integer RGB values
    /// @return Vector4 with float values (0.0-1.0) for Scene Data
    Mosaic::Math::Vector4 toVector4(Mosaic::Color const& color);

    /// @brief Convert Mosaic::Color to Math::Vector3 (RGB) for Scene Data
    /// @param color Source color with exact integer RGB values
    /// @return Vector3 with float RGB values (0.0-1.0) for Scene Data
    Mosaic::Math::Vector3 toVector3(Mosaic::Color const& color);

    /// @brief Convert Math::Vector4 to Mosaic::Color
    /// @param rgba Vector4 containing RGBA values (0.0-1.0)
    /// @return Core color with exact integer RGB values
    Mosaic::Color fromVector4(Mosaic::Math::Vector4 const& rgba);

    /// @brief Convert Math::Vector3 to Mosaic::Color with optional alpha
    /// @param rgb Vector3 containing RGB values (0.0-1.0)
    /// @param alpha Alpha component (0.0-1.0), defaults to 1.0
    /// @return Core color with exact integer RGB values
    Mosaic::Color fromVector3(Mosaic::Math::Vector3 const& rgb, float alpha = 1.0f);

    /// @brief Parse color string that can be either a color name, hex format, or comma-separated values
    /// @param colorString Color name (e.g., "crimson"), name with alpha (e.g., "red@0.5", "blue@25%"), hex format ("#RRGGBB" or "#RRGGBBAA"), or "r,g,b,a" format (integer 0-255 preferred, float 0.0-1.0 fallback)
    /// @param defaultColor Default color to use if parsing fails
    /// @return Mosaic::Color with exact integer RGB values
    Mosaic::Color parseColorStringOrName(String const& colorString, Mosaic::Color const& defaultColor);

    /// @brief Parse comma-separated or hex color string to Mosaic::Color
    /// @param colorString String in "r,g,b,a" format (integer 0-255 preferred, float 0.0-1.0 fallback) or hex format ("#RRGGBB" or "#RRGGBBAA")
    /// @param defaultColor Default color to use if parsing fails
    /// @return Mosaic::Color with exact integer RGB values
    Mosaic::Color parseColorString(String const& colorString, Mosaic::Color const& defaultColor);

    /// @brief Serialize Mosaic::Color to comma-separated string
    /// @param color Mosaic color with exact integer RGB values
    /// @return Color string in format "r,g,b,a" (integer 0-255 values)
    String serializeColor(Mosaic::Color const& color);
}
