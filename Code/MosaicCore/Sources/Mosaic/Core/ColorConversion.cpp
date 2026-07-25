#include "Mosaic/Core/ColorConversion.hpp"
#include "Mosaic/Core/ColorNames.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Core/StringUtilities.hpp"

#include <algorithm>
#include <sstream>

namespace Mosaic
{
    Mosaic::Math::Vector4 toVector4(Mosaic::Color const& color)
    {
        return color.toVector4();
    }

    Mosaic::Math::Vector3 toVector3(Mosaic::Color const& color)
    {
        return color.toVector3();
    }

    Mosaic::Color fromVector4(Mosaic::Math::Vector4 const& rgba)
    {
        return Mosaic::Color(rgba);
    }

    Mosaic::Color fromVector3(Mosaic::Math::Vector3 const& rgb, float alpha)
    {
        return Mosaic::Color(rgb, alpha);
    }

    Mosaic::Color parseColorStringOrName(String const& colorString, Mosaic::Color const& defaultColor)
    {
        if (colorString.isEmpty())
        {
            return defaultColor;
        }

        // Check for color name with alpha modifier: "colorname@alpha" or "colorname@percentage%"
        size_t atPos = colorString.findFirstOf('@');
        if (atPos != String::InvalidIndex && atPos > 0 && atPos < colorString.getCount() - 1)
        {
            String colorName = colorString.substring(0, atPos);
            String alphaStr = colorString.substring(atPos + 1);

            // Try to get the base color
            auto namedColor = ColorNames::getColor(colorName);
            if (namedColor.hasValue())
            {
                // Parse alpha value
                uint8 alphaValue = defaultColor.alpha;
                // Check for percentage format (e.g., "25%")
                if (!alphaStr.isEmpty() && alphaStr.back() == '%')
                {
                    String percentStr = alphaStr.substring(0, alphaStr.getCount() - 1);
                    auto percent = StringUtilities::tryParseFloat(percentStr);

                    if (percent.hasValue())
                    {
                        alphaValue = static_cast<uint8>(std::clamp(percent.getValue() / 100.0f, 0.0f, 1.0f) * 255.0f);
                    }
                }
                else
                {
                    // Decimal format (e.g., "0.5")
                    auto alphaFloat = StringUtilities::tryParseFloat(alphaStr);

                    if (alphaFloat.hasValue())
                    {
                        alphaValue = static_cast<uint8>(std::clamp(alphaFloat.getValue(), 0.0f, 1.0f) * 255.0f);
                    }
                }

                // Return color with modified alpha
                Mosaic::Color result = namedColor.getValue();
                result.alpha = alphaValue;
                return result;
            }
        }

        // Try to parse as regular color name
        auto namedColor = ColorNames::getColor(colorString);
        if (namedColor.hasValue())
        {
            return namedColor.getValue();
        }

        // Fall back to comma-separated value parsing
        return parseColorString(colorString, defaultColor);
    }

    Mosaic::Color parseColorString(String const& colorString, Mosaic::Color const& defaultColor)
    {
        if (colorString.isEmpty())
        {
            return defaultColor;
        }

        if (!colorString.isEmpty() && colorString[0] == '#')
        {
            String hexStr = colorString.substring(1);
            size_t hexLen = hexStr.getCount();

            if (hexLen == 6 || hexLen == 8)
            {
                try
                {
                    unsigned long value = std::stoul(hexStr.asPointer(), nullptr, 16);
                    
                    if (hexLen == 6)
                    {
                        uint8 r = static_cast<uint8>((value >> 16) & 0xFF);
                        uint8 g = static_cast<uint8>((value >> 8) & 0xFF);
                        uint8 b = static_cast<uint8>(value & 0xFF);
                        return Mosaic::Color(r, g, b, defaultColor.alpha);
                    }
                    else
                    {
                        uint8 r = static_cast<uint8>((value >> 24) & 0xFF);
                        uint8 g = static_cast<uint8>((value >> 16) & 0xFF);
                        uint8 b = static_cast<uint8>((value >> 8) & 0xFF);
                        uint8 a = static_cast<uint8>(value & 0xFF);
                        return Mosaic::Color(r, g, b, a);
                    }
                }
                catch (...)
                {
                    return defaultColor;
                }
            }
        }

        uint8 values[4] = {defaultColor.red, defaultColor.green, defaultColor.blue, defaultColor.alpha};

        std::stringstream ss(colorString.asPointer());
        std::string component;
        int i = 0;

        while (std::getline(ss, component, ',') && i < 4)
        {
            auto parsed = StringUtilities::tryParseFloat(component);
            if (parsed.hasValue())
            {
                float floatValue = parsed.getValue();
                if (floatValue > 1.0f)
                {
                    int intValue = static_cast<int>(floatValue);
                    values[i] = static_cast<uint8>(std::clamp(intValue, 0, 255));
                }
                else
                {
                    values[i] = static_cast<uint8>(std::clamp(floatValue, 0.0f, 1.0f) * 255.0f);
                }
            }
            i++;
        }

        return Mosaic::Color(values[0], values[1], values[2], values[3]);
    }

    String serializeColor(Mosaic::Color const& color)
    {
        std::ostringstream oss;
        oss << static_cast<int>(color.red) << ","
            << static_cast<int>(color.green) << ","
            << static_cast<int>(color.blue) << ","
            << static_cast<int>(color.alpha);
        return oss.str();
    }
}
