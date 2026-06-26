#pragma once

#include "Mosaic/Builtins/Data/Palette.hpp"

namespace Mosaic::Data::StandardPalettes
{
    /// @brief 4-color CGA palette (Color Graphics Adapter)
    Palette const& cga4();

    /// @brief 16-color EGA palette (Enhanced Graphics Adapter)
    Palette const& ega16();

    /// @brief 256-color VGA palette (Video Graphics Array)
    Palette const& vga256();
}

