#pragma once

#include "Mosaic/Core/Color.hpp"
#include "Mosaic/Core/Common.hpp"

namespace Mosaic
{
    /// @brief CSS Color Module Level 3 SVG color constants with exact W3C RGB values
    /// @details All 147 standardized color names using precise integer RGB values (0-255)
    /// as the single source of truth for color definitions throughout Mosaic
    class ColorConstants final
    {
    public:
        // CSS Color Module Level 3 SVG colors - exact W3C RGB values (0-255)
        static constexpr Color AliceBlue = Color(240, 248, 255);
        static constexpr Color AntiqueWhite = Color(250, 235, 215);
        static constexpr Color Aqua = Color(0, 255, 255);
        static constexpr Color Aquamarine = Color(127, 255, 212);
        static constexpr Color Azure = Color(240, 255, 255);
        static constexpr Color Beige = Color(245, 245, 220);
        static constexpr Color Bisque = Color(255, 228, 196);
        static constexpr Color Black = Color(0, 0, 0);
        static constexpr Color BlanchedAlmond = Color(255, 235, 205);
        static constexpr Color Blue = Color(0, 0, 255);
        static constexpr Color BlueViolet = Color(138, 43, 226);
        static constexpr Color Brown = Color(165, 42, 42);
        static constexpr Color BurlyWood = Color(222, 184, 135);
        static constexpr Color CadetBlue = Color(95, 158, 160);
        static constexpr Color Chartreuse = Color(127, 255, 0);
        static constexpr Color Chocolate = Color(210, 105, 30);
        static constexpr Color Coral = Color(255, 127, 80);
        static constexpr Color CornflowerBlue = Color(100, 149, 237);
        static constexpr Color Cornsilk = Color(255, 248, 220);
        static constexpr Color Crimson = Color(220, 20, 60);
        static constexpr Color Cyan = Color(0, 255, 255);
        static constexpr Color DarkBlue = Color(0, 0, 139);
        static constexpr Color DarkCyan = Color(0, 139, 139);
        static constexpr Color DarkGoldenRod = Color(184, 134, 11);
        static constexpr Color DarkGray = Color(169, 169, 169);
        static constexpr Color DarkGrey = Color(169, 169, 169);
        static constexpr Color DarkGreen = Color(0, 100, 0);
        static constexpr Color DarkKhaki = Color(189, 183, 107);
        static constexpr Color DarkMagenta = Color(139, 0, 139);
        static constexpr Color DarkOliveGreen = Color(85, 107, 47);
        static constexpr Color DarkOrange = Color(255, 140, 0);
        static constexpr Color DarkOrchid = Color(153, 50, 204);
        static constexpr Color DarkRed = Color(139, 0, 0);
        static constexpr Color DarkSalmon = Color(233, 150, 122);
        static constexpr Color DarkSeaGreen = Color(143, 188, 143);
        static constexpr Color DarkSlateBlue = Color(72, 61, 139);
        static constexpr Color DarkSlateGray = Color(47, 79, 79);
        static constexpr Color DarkSlateGrey = Color(47, 79, 79);
        static constexpr Color DarkTurquoise = Color(0, 206, 209);
        static constexpr Color DarkViolet = Color(148, 0, 211);
        static constexpr Color DeepPink = Color(255, 20, 147);
        static constexpr Color DeepSkyBlue = Color(0, 191, 255);
        static constexpr Color DimGray = Color(105, 105, 105);
        static constexpr Color DimGrey = Color(105, 105, 105);
        static constexpr Color DodgerBlue = Color(30, 144, 255);
        static constexpr Color FireBrick = Color(178, 34, 34);
        static constexpr Color FloralWhite = Color(255, 250, 240);
        static constexpr Color ForestGreen = Color(34, 139, 34);
        static constexpr Color Fuchsia = Color(255, 0, 255);
        static constexpr Color Gainsboro = Color(220, 220, 220);
        static constexpr Color GhostWhite = Color(248, 248, 255);
        static constexpr Color Gold = Color(255, 215, 0);
        static constexpr Color GoldenRod = Color(218, 165, 32);
        static constexpr Color Gray = Color(128, 128, 128);
        static constexpr Color Grey = Color(128, 128, 128);
        static constexpr Color Green = Color(0, 128, 0);
        static constexpr Color GreenYellow = Color(173, 255, 47);
        static constexpr Color HoneyDew = Color(240, 255, 240);
        static constexpr Color HotPink = Color(255, 105, 180);
        static constexpr Color IndianRed = Color(205, 92, 92);
        static constexpr Color Indigo = Color(75, 0, 130);
        static constexpr Color Ivory = Color(255, 255, 240);
        static constexpr Color Khaki = Color(240, 230, 140);
        static constexpr Color Lavender = Color(230, 230, 250);
        static constexpr Color LavenderBlush = Color(255, 240, 245);
        static constexpr Color LawnGreen = Color(124, 252, 0);
        static constexpr Color LemonChiffon = Color(255, 250, 205);
        static constexpr Color LightBlue = Color(173, 216, 230);
        static constexpr Color LightCoral = Color(240, 128, 128);
        static constexpr Color LightCyan = Color(224, 255, 255);
        static constexpr Color LightGoldenRodYellow = Color(250, 250, 210);
        static constexpr Color LightGray = Color(211, 211, 211);
        static constexpr Color LightGrey = Color(211, 211, 211);
        static constexpr Color LightGreen = Color(144, 238, 144);
        static constexpr Color LightPink = Color(255, 182, 193);
        static constexpr Color LightSalmon = Color(255, 160, 122);
        static constexpr Color LightSeaGreen = Color(32, 178, 170);
        static constexpr Color LightSkyBlue = Color(135, 206, 250);
        static constexpr Color LightSlateGray = Color(119, 136, 153);
        static constexpr Color LightSlateGrey = Color(119, 136, 153);
        static constexpr Color LightSteelBlue = Color(176, 196, 222);
        static constexpr Color LightYellow = Color(255, 255, 224);
        static constexpr Color Lime = Color(0, 255, 0);
        static constexpr Color LimeGreen = Color(50, 205, 50);
        static constexpr Color Linen = Color(250, 240, 230);
        static constexpr Color Magenta = Color(255, 0, 255);
        static constexpr Color Maroon = Color(128, 0, 0);
        static constexpr Color MediumAquaMarine = Color(102, 205, 170);
        static constexpr Color MediumBlue = Color(0, 0, 205);
        static constexpr Color MediumOrchid = Color(186, 85, 211);
        static constexpr Color MediumPurple = Color(147, 112, 219);
        static constexpr Color MediumSeaGreen = Color(60, 179, 113);
        static constexpr Color MediumSlateBlue = Color(123, 104, 238);
        static constexpr Color MediumSpringGreen = Color(0, 250, 154);
        static constexpr Color MediumTurquoise = Color(72, 209, 204);
        static constexpr Color MediumVioletRed = Color(199, 21, 133);
        static constexpr Color MidnightBlue = Color(25, 25, 112);
        static constexpr Color MintCream = Color(245, 255, 250);
        static constexpr Color MistyRose = Color(255, 228, 225);
        static constexpr Color Moccasin = Color(255, 228, 181);
        static constexpr Color NavajoWhite = Color(255, 222, 173);
        static constexpr Color Navy = Color(0, 0, 128);
        static constexpr Color OldLace = Color(253, 245, 230);
        static constexpr Color Olive = Color(128, 128, 0);
        static constexpr Color OliveDrab = Color(107, 142, 35);
        static constexpr Color Orange = Color(255, 165, 0);
        static constexpr Color OrangeRed = Color(255, 69, 0);
        static constexpr Color Orchid = Color(218, 112, 214);
        static constexpr Color PaleGoldenRod = Color(238, 232, 170);
        static constexpr Color PaleGreen = Color(152, 251, 152);
        static constexpr Color PaleTurquoise = Color(175, 238, 238);
        static constexpr Color PaleVioletRed = Color(219, 112, 147);
        static constexpr Color PapayaWhip = Color(255, 239, 213);
        static constexpr Color PeachPuff = Color(255, 218, 185);
        static constexpr Color Peru = Color(205, 133, 63);
        static constexpr Color Pink = Color(255, 192, 203);
        static constexpr Color Plum = Color(221, 160, 221);
        static constexpr Color PowderBlue = Color(176, 224, 230);
        static constexpr Color Purple = Color(128, 0, 128);
        static constexpr Color Red = Color(255, 0, 0);
        static constexpr Color RosyBrown = Color(188, 143, 143);
        static constexpr Color RoyalBlue = Color(65, 105, 225);
        static constexpr Color SaddleBrown = Color(139, 69, 19);
        static constexpr Color Salmon = Color(250, 128, 114);
        static constexpr Color SandyBrown = Color(244, 164, 96);
        static constexpr Color SeaGreen = Color(46, 139, 87);
        static constexpr Color SeaShell = Color(255, 245, 238);
        static constexpr Color Sienna = Color(160, 82, 45);
        static constexpr Color Silver = Color(192, 192, 192);
        static constexpr Color SkyBlue = Color(135, 206, 235);
        static constexpr Color SlateBlue = Color(106, 90, 205);
        static constexpr Color SlateGray = Color(112, 128, 144);
        static constexpr Color SlateGrey = Color(112, 128, 144);
        static constexpr Color Snow = Color(255, 250, 250);
        static constexpr Color SpringGreen = Color(0, 255, 127);
        static constexpr Color SteelBlue = Color(70, 130, 180);
        static constexpr Color Tan = Color(210, 180, 140);
        static constexpr Color Teal = Color(0, 128, 128);
        static constexpr Color Thistle = Color(216, 191, 216);
        static constexpr Color Tomato = Color(255, 99, 71);
        static constexpr Color Turquoise = Color(64, 224, 208);
        static constexpr Color Violet = Color(238, 130, 238);
        static constexpr Color Wheat = Color(245, 222, 179);
        static constexpr Color White = Color(255, 255, 255);
        static constexpr Color WhiteSmoke = Color(245, 245, 245);
        static constexpr Color Yellow = Color(255, 255, 0);
        static constexpr Color YellowGreen = Color(154, 205, 50);

        /// @brief Convert a Color to Math::Vector4 for Scene Data compatibility
        /// @param color Color to convert
        /// @return Math::Vector4 with float values (0.0-1.0)
        static constexpr Math::Vector4 toVector4(Color const& color) noexcept
        {
            return color.toVector4();
        }

        /// @brief Convert a Color to Math::Vector3 for Scene Data compatibility
        /// @param color Color to convert
        /// @return Math::Vector3 with float RGB values (0.0-1.0)
        static constexpr Math::Vector3 toVector3(Color const& color) noexcept
        {
            return color.toVector3();
        }

        MOSAIC_STATIC_CLASS(ColorConstants)
    };
}