#pragma once

#include "Mosaic/Core/Foundation.hpp"

namespace Mosaic
{
    /// @brief Comprehensive information about a loaded font
    struct Font
    {
        String familyName;
        String styleName;
        String postscriptName;
        String version;
        String copyright;
        int numGlyphs = 0;
        int unitsPerEM = 0;
        bool isBold = false;
        bool isItalic = false;
        bool isFixedWidth = false;
        bool hasKerning = false;

        // Font metrics
        int ascender = 0;
        int descender = 0;
        int height = 0;
        int maxAdvanceWidth = 0;
        int maxAdvanceHeight = 0;

        /// @brief Reset all values to defaults
        void reset()
        {
            *this = Font{};
        }

        /// @brief Check if font info contains valid data
        bool isValid() const
        {
            return !familyName.isEmpty() && numGlyphs > 0 && unitsPerEM > 0;
        }
    };
}
