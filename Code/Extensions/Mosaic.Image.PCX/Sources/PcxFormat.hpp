#pragma once

#include "Mosaic/Core/Types.hpp"

namespace Mosaic::Pcx
{
    inline constexpr uint8 PcxSignature = 0x0A;
    inline constexpr uint32 HeaderSize = 128u;
    inline constexpr uint32 PaletteMagic = 0x0C;
    inline constexpr uint32 VgaPaletteSize = 768u;

    enum class Version : uint8
    {
        Version25 = 0,
        Version28WithPalette = 2,
        Version28WithoutPalette = 3,
        PaintbrushWindows = 4,
        Version30 = 5,
    };

    enum class Encoding : uint8
    {
        None = 0,
        RleCompression = 1,
    };

    enum class PaletteInfo : uint8
    {
        ColorOrBw = 1,
        Grayscale = 2,
    };

#if defined(_MSC_VER)
#pragma pack(push, 1)
#else
#pragma pack(push)
#pragma pack(1)
#endif

    struct Header
    {
        uint8 manufacturer;
        uint8 version;
        uint8 encoding;
        uint8 bitsPerPlane;
        uint16 xMin;
        uint16 yMin;
        uint16 xMax;
        uint16 yMax;
        uint16 hDpi;
        uint16 vDpi;
        uint8 egaPalette[48];
        uint8 reserved1;
        uint8 numPlanes;
        uint16 bytesPerPlaneLine;
        uint16 paletteInfo;
        uint16 hScreenSize;
        uint16 vScreenSize;
        uint8 reserved2[54];
    };

#pragma pack(pop)

    static_assert(sizeof(Header) == 128, "Pcx::Header must be 128 bytes");

    inline constexpr int getWidth(Header const& header)
    {
        return static_cast<int>(header.xMax - header.xMin + 1);
    }

    inline constexpr int getHeight(Header const& header)
    {
        return static_cast<int>(header.yMax - header.yMin + 1);
    }

    inline constexpr int getBitsPerPixel(Header const& header)
    {
        return static_cast<int>(header.bitsPerPlane * header.numPlanes);
    }

    inline bool hasPcxSignature(uint8 const* data, usize size)
    {
        if (size < 3)
        {
            return false;
        }

        uint8 const manufacturer = data[0];
        uint8 const version = data[1];
        uint8 const encoding = data[2];

        bool const validManufacturer = (manufacturer == PcxSignature);
        bool const validVersion = (version <= static_cast<uint8>(Version::Version30));
        bool const validEncoding = (encoding <= static_cast<uint8>(Encoding::RleCompression));

        return validManufacturer && validVersion && validEncoding;
    }
}
