#pragma once

#include "Mosaic/Core/Math.hpp"

namespace Mosaic
{
    /// @brief Dedicated color type using exact integer RGB values as source of truth
    /// @details Stores RGBA as integers (0-255) matching W3C CSS specification exactly
    /// Provides conversions to Math::Vector types for Scene Data compatibility
    class Color final
    {
    public:
        // Color components (0-255) - Source of Truth
        uint8 red = 0;    ///< Red component (0-255)
        uint8 green = 0;  ///< Green component (0-255)
        uint8 blue = 0;   ///< Blue component (0-255)
        uint8 alpha = 0;  ///< Alpha component (0-255)

        /// @brief Default constructor - creates transparent black (0,0,0,0)
        constexpr Color() = default;

        /// @brief Constructor with integer RGB values, alpha defaults to 255 (opaque)
        /// @param red Red component (0-255)
        /// @param green Green component (0-255)
        /// @param blue Blue component (0-255)
        /// @param alpha Alpha component (0-255), defaults to 255
        constexpr Color(uint8 red, uint8 green, uint8 blue, uint8 alpha = 255)
            : red(red)
            , green(green)
            , blue(blue)
            , alpha(alpha)
        {
        }

        /// @brief Constructor from Math::Vector4 (RGBA float 0.0-1.0)
        /// @param rgba Vector4 containing RGBA values (0.0-1.0)
        explicit Color(Math::Vector4 const& rgba)
            : red(static_cast<uint8>(rgba.data[0] * 255.0f))
            , green(static_cast<uint8>(rgba.data[1] * 255.0f))
            , blue(static_cast<uint8>(rgba.data[2] * 255.0f))
            , alpha(static_cast<uint8>(rgba.data[3] * 255.0f))
        {
        }

        /// @brief Constructor from Math::Vector3 (RGB float 0.0-1.0) with optional alpha
        /// @param rgb Vector3 containing RGB values (0.0-1.0)
        /// @param alphaFloat Alpha component (0.0-1.0), defaults to 1.0
        explicit Color(Math::Vector3 const& rgb, float alphaFloat = 1.0f)
            : red(static_cast<uint8>(rgb.data[0] * 255.0f))
            , green(static_cast<uint8>(rgb.data[1] * 255.0f))
            , blue(static_cast<uint8>(rgb.data[2] * 255.0f))
            , alpha(static_cast<uint8>(alphaFloat * 255.0f))
        {
        }

        /// @brief Convert to Math::Vector4 (RGBA as floats 0.0-1.0)
        /// @return Vector4 containing RGBA values for Scene Data compatibility
        constexpr Math::Vector4 toVector4() const
        {
            return Math::Vector4{{red / 255.0f, green / 255.0f, blue / 255.0f, alpha / 255.0f}};
        }

        /// @brief Convert to Math::Vector3 (RGB only as floats 0.0-1.0, discards alpha)
        /// @return Vector3 containing RGB values for Scene Data compatibility
        constexpr Math::Vector3 toVector3() const
        {
            return Math::Vector3{{red / 255.0f, green / 255.0f, blue / 255.0f}};
        }

        /// @brief Get RGB as Math::Vector3 (alias for toVector3)
        /// @return Vector3 containing RGB values (0.0-1.0)
        constexpr Math::Vector3 toRgb() const
        {
            return toVector3();
        }

        /// @brief Get RGBA as Math::Vector4 (alias for toVector4)
        /// @return Vector4 containing RGBA values (0.0-1.0)
        constexpr Math::Vector4 toRgba() const
        {
            return toVector4();
        }

        /// @brief Create Color from exact RGB integer values with specified alpha
        /// @param r Red component (0-255)
        /// @param g Green component (0-255)
        /// @param b Blue component (0-255)
        /// @param a Alpha component (0-255)
        /// @return Color with specified RGBA values
        static constexpr Color fromRGBA(uint8 r, uint8 g, uint8 b, uint8 a = 255)
        {
            return Color(r, g, b, a);
        }

        /// @brief Create Color from exact RGB integer values, alpha set to 255 (opaque)
        /// @param r Red component (0-255)
        /// @param g Green component (0-255)
        /// @param b Blue component (0-255)
        /// @return Opaque Color with specified RGB values
        static constexpr Color fromRGB(uint8 r, uint8 g, uint8 b)
        {
            return Color(r, g, b, 255);
        }

        /// @brief Create Color with specified alpha, keeping RGB values
        /// @param newAlpha New alpha value (0-255)
        /// @return Color with same RGB but new alpha
        constexpr Color withAlpha(uint8 newAlpha) const
        {
            return Color(red, green, blue, newAlpha);
        }

        /// @brief Check if color is transparent (alpha == 0)
        /// @return True if completely transparent
        constexpr bool isTransparent() const
        {
            return alpha == 0;
        }

        /// @brief Check if color is opaque (alpha == 255)
        /// @return True if completely opaque
        constexpr bool isOpaque() const
        {
            return alpha == 255;
        }

        /// @brief Linear interpolation between two colors
        /// @param other Target color
        /// @param t Interpolation factor (0.0-1.0)
        /// @return Interpolated color
        Color lerp(Color const& other, float t) const
        {
            float const inv_t = 1.0f - t;
            return Color(
                static_cast<uint8>(red * inv_t + other.red * t),
                static_cast<uint8>(green * inv_t + other.green * t),
                static_cast<uint8>(blue * inv_t + other.blue * t),
                static_cast<uint8>(alpha * inv_t + other.alpha * t));
        }

        /// @brief Equality comparison
        constexpr bool operator==(Color const& other) const
        {
            return red == other.red && green == other.green && blue == other.blue && alpha == other.alpha;
        }

        /// @brief Inequality comparison
        constexpr bool operator!=(Color const& other) const
        {
            return !(*this == other);
        }
    };
}
