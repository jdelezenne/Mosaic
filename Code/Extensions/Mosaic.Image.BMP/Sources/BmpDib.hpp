#pragma once

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Core/Types.hpp"

namespace Mosaic::Bmp
{
    struct BmpDibResult
    {
        bool success = false;
        Data::ImageBuffer image;
        Vector<uint8> pixels;
        usize pixelArrayOffset = 0;
        usize rowStride = 0;
        bool bottomUp = true;
    };

    BmpDibResult decodeBmpDib(uint8 const* data, usize size, Optional<uint32> const& rowsOverride = {});
}
