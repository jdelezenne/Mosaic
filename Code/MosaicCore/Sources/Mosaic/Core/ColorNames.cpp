#include "Mosaic/Core/ColorNames.hpp"
#include "Mosaic/Core/ColorConstants.hpp"

#include <algorithm>
#include <cctype>

namespace Mosaic
{
    Optional<Mosaic::Color> ColorNames::getColor(String const& colorName)
    {
        String const lowerName = toLowercase(colorName);
        ColorMap const& colorMap = getColorMap();

        auto it = colorMap.find(lowerName);
        if (it != colorMap.end())
        {
            return it->second;
        }

        return std::nullopt;
    }

    bool ColorNames::hasColor(String const& colorName)
    {
        String const lowerName = toLowercase(colorName);
        ColorMap const& colorMap = getColorMap();
        return colorMap.find(lowerName) != colorMap.end();
    }

    Vector<String> ColorNames::getAllColorNames()
    {
        ColorMap const& colorMap = getColorMap();
        Vector<String> names;
        names.reserve(colorMap.getCount());

        for (auto const& pair : colorMap)
        {
            names.append(pair.first);
        }

        std::sort(names.begin(), names.end());
        return names;
    }

    ColorNames::ColorMap const& ColorNames::getColorMap()
    {
        static ColorMap const colorMap = {
            // All CSS Color Module Level 3 SVG colors (lowercase keys for case-insensitive lookup)
            {"aliceblue", ColorConstants::AliceBlue},
            {"antiquewhite", ColorConstants::AntiqueWhite},
            {"aqua", ColorConstants::Aqua},
            {"aquamarine", ColorConstants::Aquamarine},
            {"azure", ColorConstants::Azure},
            {"beige", ColorConstants::Beige},
            {"bisque", ColorConstants::Bisque},
            {"black", ColorConstants::Black},
            {"blanchedalmond", ColorConstants::BlanchedAlmond},
            {"blue", ColorConstants::Blue},
            {"blueviolet", ColorConstants::BlueViolet},
            {"brown", ColorConstants::Brown},
            {"burlywood", ColorConstants::BurlyWood},
            {"cadetblue", ColorConstants::CadetBlue},
            {"chartreuse", ColorConstants::Chartreuse},
            {"chocolate", ColorConstants::Chocolate},
            {"coral", ColorConstants::Coral},
            {"cornflowerblue", ColorConstants::CornflowerBlue},
            {"cornsilk", ColorConstants::Cornsilk},
            {"crimson", ColorConstants::Crimson},
            {"cyan", ColorConstants::Cyan},
            {"darkblue", ColorConstants::DarkBlue},
            {"darkcyan", ColorConstants::DarkCyan},
            {"darkgoldenrod", ColorConstants::DarkGoldenRod},
            {"darkgray", ColorConstants::DarkGray},
            {"darkgrey", ColorConstants::DarkGrey},
            {"darkgreen", ColorConstants::DarkGreen},
            {"darkkhaki", ColorConstants::DarkKhaki},
            {"darkmagenta", ColorConstants::DarkMagenta},
            {"darkolivegreen", ColorConstants::DarkOliveGreen},
            {"darkorange", ColorConstants::DarkOrange},
            {"darkorchid", ColorConstants::DarkOrchid},
            {"darkred", ColorConstants::DarkRed},
            {"darksalmon", ColorConstants::DarkSalmon},
            {"darkseagreen", ColorConstants::DarkSeaGreen},
            {"darkslateblue", ColorConstants::DarkSlateBlue},
            {"darkslategray", ColorConstants::DarkSlateGray},
            {"darkslategrey", ColorConstants::DarkSlateGrey},
            {"darkturquoise", ColorConstants::DarkTurquoise},
            {"darkviolet", ColorConstants::DarkViolet},
            {"deeppink", ColorConstants::DeepPink},
            {"deepskyblue", ColorConstants::DeepSkyBlue},
            {"dimageBufferray", ColorConstants::DimGray},
            {"dimageBufferrey", ColorConstants::DimGrey},
            {"dodgerblue", ColorConstants::DodgerBlue},
            {"firebrick", ColorConstants::FireBrick},
            {"floralwhite", ColorConstants::FloralWhite},
            {"forestgreen", ColorConstants::ForestGreen},
            {"fuchsia", ColorConstants::Fuchsia},
            {"gainsboro", ColorConstants::Gainsboro},
            {"ghostwhite", ColorConstants::GhostWhite},
            {"gold", ColorConstants::Gold},
            {"goldenrod", ColorConstants::GoldenRod},
            {"gray", ColorConstants::Gray},
            {"grey", ColorConstants::Grey},
            {"green", ColorConstants::Green},
            {"greenyellow", ColorConstants::GreenYellow},
            {"honeydew", ColorConstants::HoneyDew},
            {"hotpink", ColorConstants::HotPink},
            {"indianred", ColorConstants::IndianRed},
            {"indigo", ColorConstants::Indigo},
            {"ivory", ColorConstants::Ivory},
            {"khaki", ColorConstants::Khaki},
            {"lavender", ColorConstants::Lavender},
            {"lavenderblush", ColorConstants::LavenderBlush},
            {"lawngreen", ColorConstants::LawnGreen},
            {"lemonchiffon", ColorConstants::LemonChiffon},
            {"lightblue", ColorConstants::LightBlue},
            {"lightcoral", ColorConstants::LightCoral},
            {"lightcyan", ColorConstants::LightCyan},
            {"lightgoldenrodyellow", ColorConstants::LightGoldenRodYellow},
            {"lightgray", ColorConstants::LightGray},
            {"lightgrey", ColorConstants::LightGrey},
            {"lightgreen", ColorConstants::LightGreen},
            {"lightpink", ColorConstants::LightPink},
            {"lightsalmon", ColorConstants::LightSalmon},
            {"lightseagreen", ColorConstants::LightSeaGreen},
            {"lightskyblue", ColorConstants::LightSkyBlue},
            {"lightslategray", ColorConstants::LightSlateGray},
            {"lightslategrey", ColorConstants::LightSlateGrey},
            {"lightsteelblue", ColorConstants::LightSteelBlue},
            {"lightyellow", ColorConstants::LightYellow},
            {"lime", ColorConstants::Lime},
            {"limegreen", ColorConstants::LimeGreen},
            {"linen", ColorConstants::Linen},
            {"magenta", ColorConstants::Magenta},
            {"maroon", ColorConstants::Maroon},
            {"mediumaquamarine", ColorConstants::MediumAquaMarine},
            {"mediumblue", ColorConstants::MediumBlue},
            {"mediumorchid", ColorConstants::MediumOrchid},
            {"mediumpurple", ColorConstants::MediumPurple},
            {"mediumseagreen", ColorConstants::MediumSeaGreen},
            {"mediumslateblue", ColorConstants::MediumSlateBlue},
            {"mediumspringgreen", ColorConstants::MediumSpringGreen},
            {"mediumturquoise", ColorConstants::MediumTurquoise},
            {"mediumvioletred", ColorConstants::MediumVioletRed},
            {"midnightblue", ColorConstants::MidnightBlue},
            {"mintcream", ColorConstants::MintCream},
            {"mistyrose", ColorConstants::MistyRose},
            {"moccasin", ColorConstants::Moccasin},
            {"navajowhite", ColorConstants::NavajoWhite},
            {"navy", ColorConstants::Navy},
            {"oldlace", ColorConstants::OldLace},
            {"olive", ColorConstants::Olive},
            {"olivedrab", ColorConstants::OliveDrab},
            {"orange", ColorConstants::Orange},
            {"orangered", ColorConstants::OrangeRed},
            {"orchid", ColorConstants::Orchid},
            {"palegoldenrod", ColorConstants::PaleGoldenRod},
            {"palegreen", ColorConstants::PaleGreen},
            {"paleturquoise", ColorConstants::PaleTurquoise},
            {"palevioletred", ColorConstants::PaleVioletRed},
            {"papayawhip", ColorConstants::PapayaWhip},
            {"peachpuff", ColorConstants::PeachPuff},
            {"peru", ColorConstants::Peru},
            {"pink", ColorConstants::Pink},
            {"plum", ColorConstants::Plum},
            {"powderblue", ColorConstants::PowderBlue},
            {"purple", ColorConstants::Purple},
            {"red", ColorConstants::Red},
            {"rosybrown", ColorConstants::RosyBrown},
            {"royalblue", ColorConstants::RoyalBlue},
            {"saddlebrown", ColorConstants::SaddleBrown},
            {"salmon", ColorConstants::Salmon},
            {"sandybrown", ColorConstants::SandyBrown},
            {"seagreen", ColorConstants::SeaGreen},
            {"seashell", ColorConstants::SeaShell},
            {"sienna", ColorConstants::Sienna},
            {"silver", ColorConstants::Silver},
            {"skyblue", ColorConstants::SkyBlue},
            {"slateblue", ColorConstants::SlateBlue},
            {"slategray", ColorConstants::SlateGray},
            {"slategrey", ColorConstants::SlateGrey},
            {"snow", ColorConstants::Snow},
            {"springgreen", ColorConstants::SpringGreen},
            {"steelblue", ColorConstants::SteelBlue},
            {"tan", ColorConstants::Tan},
            {"teal", ColorConstants::Teal},
            {"thistle", ColorConstants::Thistle},
            {"tomato", ColorConstants::Tomato},
            {"turquoise", ColorConstants::Turquoise},
            {"violet", ColorConstants::Violet},
            {"wheat", ColorConstants::Wheat},
            {"white", ColorConstants::White},
            {"whitesmoke", ColorConstants::WhiteSmoke},
            {"yellow", ColorConstants::Yellow},
            {"yellowgreen", ColorConstants::YellowGreen}};

        return colorMap;
    }

    String ColorNames::toLowercase(String const& str)
    {
        String result = str;
        std::transform(result.begin(), result.end(), result.begin(), [](unsigned char c)
                       {
                           return std::tolower(c);
                       });
        return result;
    }
}
