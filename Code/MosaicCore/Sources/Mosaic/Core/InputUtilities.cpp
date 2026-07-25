#include "Mosaic/Core/InputUtilities.hpp"

#include "Mosaic/Core/Foundation.hpp"

namespace Mosaic
{
    String InputUtilities::getModifierPrefixLabels(int mods)
    {
        String out;

#if defined(MOSAIC_PLATFORM_MACOS)
        if (mods & Mod::Super)
        {
            out += "Command+";
        }
#else
        if (mods & Mod::Super)
        {
            // Windows/Linux label for Super
#if defined(MOSAIC_PLATFORM_WINDOWS)
            out += "Win+";
#else
            out += "Super+";
#endif
        }
#endif

        if (mods & Mod::Control)
        {
            out += "Ctrl+";
        }

        if (mods & Mod::Alt)
        {
            out += "Alt+";
        }

        if (mods & Mod::Shift)
        {
            out += "Shift+";
        }

        return out;
    }
}
