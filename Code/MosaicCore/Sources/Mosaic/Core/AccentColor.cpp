#include "Mosaic/Core/AccentColor.hpp"

#include "Mosaic/Core/StringUtilities.hpp"

#include <algorithm>

namespace Mosaic
{
    Color AccentColorUtilities::getColor(AccentColor accentColor)
    {
        switch (accentColor)
        {
            case AccentColor::Blue:
                return BlueColor;

            case AccentColor::Purple:
                return PurpleColor;

            case AccentColor::Pink:
                return PinkColor;

            case AccentColor::Red:
                return RedColor;

            case AccentColor::Orange:
                return OrangeColor;

            case AccentColor::Yellow:
                return YellowColor;

            case AccentColor::Green:
                return GreenColor;

            case AccentColor::Gray:
                return GrayColor;

            case AccentColor::System:
            case AccentColor::Theme:
            default:
                return BlueColor;
        }
    }

    String AccentColorUtilities::toString(AccentColor accentColor)
    {
        switch (accentColor)
        {
            case AccentColor::System:
                return "system";

            case AccentColor::Theme:
                return "theme";

            case AccentColor::Blue:
                return "blue";

            case AccentColor::Purple:
                return "purple";

            case AccentColor::Pink:
                return "pink";

            case AccentColor::Red:
                return "red";

            case AccentColor::Orange:
                return "orange";

            case AccentColor::Yellow:
                return "yellow";

            case AccentColor::Green:
                return "green";

            case AccentColor::Gray:
                return "gray";

            default:
                return "";
        }
    }

    AccentColor AccentColorUtilities::fromString(String const& colorName)
    {
        String lowerName = StringUtilities::toLower(colorName);

        if (lowerName == "system")
        {
            return AccentColor::System;
        }
        else if (lowerName == "theme")
        {
            return AccentColor::Theme;
        }
        else if (lowerName == "blue")
        {
            return AccentColor::Blue;
        }
        else if (lowerName == "purple")
        {
            return AccentColor::Purple;
        }
        else if (lowerName == "pink")
        {
            return AccentColor::Pink;
        }
        else if (lowerName == "red")
        {
            return AccentColor::Red;
        }
        else if (lowerName == "orange")
        {
            return AccentColor::Orange;
        }
        else if (lowerName == "yellow")
        {
            return AccentColor::Yellow;
        }
        else if (lowerName == "green")
        {
            return AccentColor::Green;
        }
        else if (lowerName == "gray")
        {
            return AccentColor::Gray;
        }
        else
        {
            return AccentColor::Blue;
        }
    }

    String AccentColorUtilities::getDisplayName(AccentColor accentColor)
    {
        switch (accentColor)
        {
            case AccentColor::System:
                return "System";

            case AccentColor::Theme:
                return "Theme";

            case AccentColor::Blue:
                return "Blue";

            case AccentColor::Purple:
                return "Purple";

            case AccentColor::Pink:
                return "Pink";

            case AccentColor::Red:
                return "Red";

            case AccentColor::Orange:
                return "Orange";

            case AccentColor::Yellow:
                return "Yellow";

            case AccentColor::Green:
                return "Green";

            case AccentColor::Gray:
                return "Gray";

            default:
                return "";
        }
    }

    Vector<String> AccentColorUtilities::getColorNames()
    {
        Vector<String> values;
        values.reserve(getColors().size());

        for (AccentColor color : getColors())
        {
            values.append(toString(color));
        }

        return values;
    }
}
