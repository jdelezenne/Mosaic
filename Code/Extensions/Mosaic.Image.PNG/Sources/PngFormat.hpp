#pragma once

#include "Mosaic/Core/Types.hpp"

namespace Mosaic::Png
{
    inline constexpr uint8 PngSignature[8] = {0x89u, 'P', 'N', 'G', 0x0Du, 0x0Au, 0x1Au, 0x0Au};

    enum class ColorType : uint8
    {
        Grayscale = 0,
        RGB = 2,
        Palette = 3,
        GrayscaleAlpha = 4,
        RGBA = 6,
    };

    enum class Interlace : uint8
    {
        None = 0,
        Adam7 = 1,
    };

    struct Ihdr final
    {
        uint32 width = 0;
        uint32 height = 0;
        uint8 bitDepth = 0;
        uint8 colorType = 0;
        uint8 compressionMethod = 0;
        uint8 filterMethod = 0;
        uint8 interlaceMethod = 0;
    };

    inline uint32 readBeU32(uint8 const* p)
    {
        return (static_cast<uint32>(p[0]) << 24) |
               (static_cast<uint32>(p[1]) << 16) |
               (static_cast<uint32>(p[2]) << 8) |
               static_cast<uint32>(p[3]);
    }
}
