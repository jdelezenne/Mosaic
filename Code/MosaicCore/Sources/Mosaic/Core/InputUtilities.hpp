#pragma once

#include "Mosaic/Core/Common.hpp"
#include "Mosaic/Core/Foundation.hpp"

namespace Mosaic
{
    class InputUtilities
    {
    public:
        /// @brief Return platform-appropriate modifier labels concatenated with '+' suffixes (e.g., "Ctrl+Shift+")
        /// @param mods Bitmask of modifiers using UI Mod::* values (Control, Shift, Alt, Super)
        /// @return String like "Ctrl+Alt+" or "Command+Shift+"
        static String getModifierPrefixLabels(int mods);
    };
}
