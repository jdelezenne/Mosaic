#pragma once

#include "Mosaic/Core/Types.hpp"

namespace Mosaic::Bmp
{
    // File and header constants
    // File signature is 'BM' (0x4D42)

    // DIB header sizes
    inline constexpr uint32 CoreHeaderSize = 12u;   // BITMAPCOREHEADER
    inline constexpr uint32 CoreHeader2Size = 16u;  // BITMAPCOREHEADER2 (OS/2)
    inline constexpr uint32 InfoHeaderSize = 40u;   // BITMAPINFOHEADER
    inline constexpr uint32 InfoHeaderV2Size = 52u; // BITMAPV2INFOHEADER (masks)
    inline constexpr uint32 InfoHeaderV3Size = 56u; // BITMAPV3INFOHEADER (alpha mask)
    inline constexpr uint32 OS2HeaderSize = 64u;    // OS22XBITMAPHEADER (OS/2 2.x)
    inline constexpr uint32 InfoHeaderV4Size = 108u;// BITMAPV4HEADER (color space, gamma)
    inline constexpr uint32 InfoHeaderV5Size = 124u;// BITMAPV5HEADER (ICC profile)

    // Pixel defaults and utilities
    inline constexpr uint32 FileHeaderSize = 14u;   // BITMAPFILEHEADER size
    inline constexpr uint32 RgbQuadSize = 4u;       // Palette entry size (BGRA)
    inline constexpr uint32 RowAlignment = 4u;      // Rows padded to 4-byte boundaries

    // Default channel masks for 32-bit BI_RGB
    enum class DefaultMask32 : uint32
    {
        Red = 0x00FF0000u,
        Green = 0x0000FF00u,
        Blue = 0x000000FFu,
        Alpha = 0xFF000000u,
    };

    enum class Compression : uint32
    {
        Rgb = 0u,
        Rle8 = 1u,
        Rle4 = 2u,
        Bitfields = 3u,
        Jpeg = 4u,
        Png = 5u,
        AlphaBitfields = 6u,
        Cmyk = 11u,
        CmykRle8 = 12u,
        CmykRle4 = 13u,
    };

    struct RgbQuad
    {
        uint8 blue;
        uint8 green;
        uint8 red;
        uint8 reserved;
    };

#if defined(_MSC_VER)
#pragma pack(push, 1)
#else
#pragma pack(push)
#pragma pack(1)
#endif

    struct FileHeader
    {
        uint16 signature;     // 'BM' (0x4D42)
        uint32 fileSize;
        uint16 reserved1;
        uint16 reserved2;
        uint32 pixelOffset;
    };

    struct CoreHeader
    {
        uint32 headerSize;    // = 12
        uint16 width;
        uint16 height;
        uint16 planes;
        uint16 bitCount;
    };

    struct CoreHeader2
    {
        uint32 headerSize;    // = 16 (OS/2 BITMAPCOREHEADER2)
        uint32 width;
        uint32 height;
        uint16 planes;
        uint16 bitCount;
    };

    struct InfoHeader
    {
        uint32 headerSize;    // = 40
        int32 width;
        int32 height;
        uint16 planes;
        uint16 bitCount;
        uint32 compression;   // Compression
        uint32 imageSize;
        int32 xPelsPerMeter;
        int32 yPelsPerMeter;
        uint32 colorsUsed;
        uint32 colorsImportant;
    };

    struct InfoHeaderV2
    {
        uint32 headerSize;    // = 52
        int32 width;
        int32 height;
        uint16 planes;
        uint16 bitCount;
        uint32 compression;   // Compression
        uint32 imageSize;
        int32 xPelsPerMeter;
        int32 yPelsPerMeter;
        uint32 colorsUsed;
        uint32 colorsImportant;
        uint32 redMask;
        uint32 greenMask;
        uint32 blueMask;
    };

    struct InfoHeaderV3
    {
        uint32 headerSize;    // = 56
        int32 width;
        int32 height;
        uint16 planes;
        uint16 bitCount;
        uint32 compression;   // Compression
        uint32 imageSize;
        int32 xPelsPerMeter;
        int32 yPelsPerMeter;
        uint32 colorsUsed;
        uint32 colorsImportant;
        uint32 redMask;
        uint32 greenMask;
        uint32 blueMask;
        uint32 alphaMask;
    };

    struct OS2Header
    {
        uint32 headerSize;    // = 64
        int32 width;
        int32 height;
        uint16 planes;
        uint16 bitCount;
        uint32 compression;   // Compression
        uint32 imageSize;
        int32 xPelsPerMeter;
        int32 yPelsPerMeter;
        uint32 colorsUsed;
        uint32 colorsImportant;
        uint16 units;         // Type of units used to measure resolution
        uint16 reserved;      // Pad structure to 4-byte boundary
        uint16 recording;     // Recording algorithm
        uint16 rendering;     // Halftoning algorithm
        uint32 size1;         // Reserved for halftoning algorithm use
        uint32 size2;         // Reserved for halftoning algorithm use
        uint32 colorEncoding; // Color model used in bitmap
        uint32 identifier;    // Reserved for application use
    };

    struct InfoHeaderV4
    {
        uint32 headerSize;    // = 108
        int32 width;
        int32 height;
        uint16 planes;
        uint16 bitCount;
        uint32 compression;   // Compression
        uint32 imageSize;
        int32 xPelsPerMeter;
        int32 yPelsPerMeter;
        uint32 colorsUsed;
        uint32 colorsImportant;
        uint32 redMask;
        uint32 greenMask;
        uint32 blueMask;
        uint32 alphaMask;
        uint32 colorSpaceType;
        uint32 endpoints[9];  // CIEXYZTRIPLE (9 x 32-bit fixed)
        uint32 gammaRed;
        uint32 gammaGreen;
        uint32 gammaBlue;
    };

    struct InfoHeaderV5
    {
        uint32 headerSize;    // = 124
        int32 width;
        int32 height;
        uint16 planes;
        uint16 bitCount;
        uint32 compression;   // Compression
        uint32 imageSize;
        int32 xPelsPerMeter;
        int32 yPelsPerMeter;
        uint32 colorsUsed;
        uint32 colorsImportant;
        uint32 redMask;
        uint32 greenMask;
        uint32 blueMask;
        uint32 alphaMask;
        uint32 colorSpaceType;
        uint32 endpoints[9];  // CIEXYZTRIPLE
        uint32 gammaRed;
        uint32 gammaGreen;
        uint32 gammaBlue;
        uint32 intent;
        uint32 profileData;
        uint32 profileSize;
        uint32 reserved;
    };

#pragma pack(pop)

    static_assert(sizeof(FileHeader) == 14, "Bmp::FileHeader must be 14 bytes");
    static_assert(sizeof(CoreHeader) == 12, "Bmp::CoreHeader must be 12 bytes");
    static_assert(sizeof(CoreHeader2) == 16, "Bmp::CoreHeader2 must be 16 bytes");
    static_assert(sizeof(InfoHeader) == 40, "Bmp::InfoHeader must be 40 bytes");
    static_assert(sizeof(InfoHeaderV2) == 52, "Bmp::InfoHeaderV2 must be 52 bytes");
    static_assert(sizeof(InfoHeaderV3) == 56, "Bmp::InfoHeaderV3 must be 56 bytes");
    static_assert(sizeof(OS2Header) == 64, "Bmp::OS2Header must be 64 bytes");
    static_assert(sizeof(InfoHeaderV4) == 108, "Bmp::InfoHeaderV4 must be 108 bytes");
    static_assert(sizeof(InfoHeaderV5) == 124, "Bmp::InfoHeaderV5 must be 124 bytes");

    inline bool hasBmpSignature(uint8 const* data, usize size)
    {
        return size >= 2 && data[0] == 'B' && data[1] == 'M';
    }
}
