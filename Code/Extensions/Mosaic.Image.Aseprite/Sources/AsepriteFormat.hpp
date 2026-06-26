#pragma once

#include "Mosaic/Core/Types.hpp"

namespace Mosaic::Aseprite
{
    inline constexpr uint16 AseFileMagic = 0xA5E0;
    inline constexpr uint16 AseFrameMagic = 0xF1FA;

    inline constexpr uint32 AseFileFlagLayerWithOpacity = 1;
    inline constexpr uint32 AseFileFlagCompositeGroups = 2;
    inline constexpr uint32 AseFileFlagLayerWithUuid = 4;

    inline constexpr uint16 AseFileChunkFliColor2 = 4;
    inline constexpr uint16 AseFileChunkFliColor = 11;
    inline constexpr uint16 AseFileChunkLayer = 0x2004;
    inline constexpr uint16 AseFileChunkCel = 0x2005;
    inline constexpr uint16 AseFileChunkCelExtra = 0x2006;
    inline constexpr uint16 AseFileChunkColorProfile = 0x2007;
    inline constexpr uint16 AseFileChunkExternalFile = 0x2008;
    inline constexpr uint16 AseFileChunkMask = 0x2016;
    inline constexpr uint16 AseFileChunkPath = 0x2017;
    inline constexpr uint16 AseFileChunkTags = 0x2018;
    inline constexpr uint16 AseFileChunkPalette = 0x2019;
    inline constexpr uint16 AseFileChunkUserData = 0x2020;
    inline constexpr uint16 AseFileChunkSlices = 0x2021;
    inline constexpr uint16 AseFileChunkSlice = 0x2022;
    inline constexpr uint16 AseFileChunkTileset = 0x2023;

    inline constexpr uint16 AseFileLayerImage = 0;
    inline constexpr uint16 AseFileLayerGroup = 1;
    inline constexpr uint16 AseFileLayerTilemap = 2;

    inline constexpr uint16 AseFileRawCel = 0;
    inline constexpr uint16 AseFileLinkCel = 1;
    inline constexpr uint16 AseFileCompressedCel = 2;
    inline constexpr uint16 AseFileCompressedTilemap = 3;

    inline constexpr uint16 AseFileNoColorProfile = 0;
    inline constexpr uint16 AseFileSrgbColorProfile = 1;
    inline constexpr uint16 AseFileIccColorProfile = 2;

    inline constexpr uint8 AseColorProfileFlagGamma = 1;
    inline constexpr uint8 AsePaletteFlagHasName = 1;
    inline constexpr uint8 AseUserDataFlagHasText = 1;
    inline constexpr uint8 AseUserDataFlagHasColor = 2;
    inline constexpr uint8 AseUserDataFlagHasProperties = 4;
    inline constexpr uint8 AseCelExtraFlagPreciseBounds = 1;
    inline constexpr uint8 AseSliceFlagHasCenterBounds = 1;
    inline constexpr uint8 AseSliceFlagHasPivotPoint = 2;

    enum class ColorDepth : uint16
    {
        Indexed = 8,
        Grayscale = 16,
        Rgba = 32,
    };

#pragma pack(push, 1)

    struct AsepriteHeader
    {
        uint32 fileSize;
        uint16 magic;
        uint16 frames;
        uint16 width;
        uint16 height;
        uint16 depth;
        uint32 flags;
        uint16 speed;
        uint32 next;
        uint32 frit;
        uint8 transparentIndex;
        uint8 ignore[3];
        uint16 ncolors;
        uint8 pixelWidth;
        uint8 pixelHeight;
        int16 gridX;
        int16 gridY;
        uint16 gridWidth;
        uint16 gridHeight;
        uint8 future[84];
    };

    struct AsepriteFrameHeader
    {
        uint32 size;
        uint16 magic;
        uint16 oldChunks;
        uint16 duration;
        uint8 reserved[2];
        uint32 chunks;
    };

    struct AsepriteChunk
    {
        uint32 size;
        uint16 type;
    };

#pragma pack(pop)

    inline bool hasAsepriteSignature(uint8 const* data, usize size)
    {
        if (data == nullptr || size < 4)
        {
            return false;
        }
        uint16 const magic = static_cast<uint16>(data[4]) | (static_cast<uint16>(data[5]) << 8);
        return magic == AseFileMagic;
    }
}

