#pragma once

#include "Mosaic/Core/Types.hpp"

namespace Mosaic::Ico
{
    enum class ResourceType : uint16
    {
        Icon = 1u,
        Cursor = 2u,
    };

#if defined(_MSC_VER)
#pragma pack(push, 1)
#else
#pragma pack(push)
#pragma pack(1)
#endif

    struct IconDir
    {
        uint16 reserved;  // Must be 0
        uint16 type;      // 1 = icon, 2 = cursor
        uint16 count;     // Number of images
    };

    struct IconDirEntry
    {
        uint8 width;         // 0 means 256
        uint8 height;        // 0 means 256
        uint8 colorCount;    // 0 if >= 8bpp
        uint8 reserved;      // Must be 0
        uint16 planes;       // Color planes
        uint16 bitCount;     // Bits per pixel
        uint32 bytesInRes;   // Size of image data in bytes
        uint32 imageOffset;  // Offset of image data from file start
    };

    struct CursorDirEntry
    {
        uint8 width;         // 0 means 256
        uint8 height;        // 0 means 256
        uint8 colorCount;    // 0 if >= 8bpp
        uint8 reserved;      // Must be 0
        uint16 hotspotX;     // Hotspot X for cursors
        uint16 hotspotY;     // Hotspot Y for cursors
        uint32 bytesInRes;   // Size of image data in bytes
        uint32 imageOffset;  // Offset of image data from file start
    };

#pragma pack(pop)

    static_assert(sizeof(IconDir) == 6, "Ico::IconDir must be 6 bytes");
    static_assert(sizeof(IconDirEntry) == 16, "Ico::IconDirEntry must be 16 bytes");
    static_assert(sizeof(CursorDirEntry) == 16, "Ico::CursorDirEntry must be 16 bytes");
}
