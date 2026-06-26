#pragma once

#include "Mosaic/Core/Types.hpp"

namespace Mosaic::Flic
{
    inline constexpr uint16 fliMagicNumber = 0xAF11;
    inline constexpr uint16 flcMagicNumber = 0xAF12;
    inline constexpr uint16 fliFrameMagicNumber = 0xF1FA;

    inline constexpr uint16 fliColor256Chunk = 4;
    inline constexpr uint16 fliDeltaChunk = 7;
    inline constexpr uint16 fliColor64Chunk = 11;
    inline constexpr uint16 fliLcChunk = 12;
    inline constexpr uint16 fliBlackChunk = 13;
    inline constexpr uint16 fliBrunChunk = 15;
    inline constexpr uint16 fliCopyChunk = 16;

    inline constexpr uint32 headerSize = 128u;
    inline constexpr int colormapSize = 256;

    inline constexpr uint32 defaultFliSpeed = 70;
    inline constexpr uint32 millisecondsPerSecond = 1000;
    inline constexpr int64 frameOffsetsPosition = 80;
    inline constexpr int headerPadding1Size = 68;
    inline constexpr int headerPadding2Size = 40;
    inline constexpr int frameHeaderPaddingSize = 8;
    
    inline constexpr uint16 defaultFliWidth = 320;
    inline constexpr uint16 defaultFliHeight = 200;
    
    inline constexpr int maxBrunPacketSize = 127;
    inline constexpr int maxBrunCopySize = 128;
    inline constexpr int maxLcPacketSize = 127;
    inline constexpr int maxLcCopySize = 128;
    inline constexpr int minCompressionRunLength = 4;
    inline constexpr uint8 maxPacketCount = 255;

    struct Header
    {
        uint32 fileSize;
        uint16 magic;
        uint16 frames;
        uint16 width;
        uint16 height;
        uint16 depth;
        uint16 flags;
        uint32 speed;
        uint32 oframe1;
        uint32 oframe2;
    };

    struct FrameHeader
    {
        uint32 size;
        uint16 magic;
        uint16 chunks;
    };

    struct ChunkHeader
    {
        uint32 size;
        uint16 type;
    };

    struct Color
    {
        uint8 r;
        uint8 g;
        uint8 b;

        Color()
            : r(0)
            , g(0)
            , b(0)
        {
        }

        Color(uint8 r, uint8 g, uint8 b)
            : r(r)
            , g(g)
            , b(b)
        {
        }

        bool operator==(Color const& other) const
        {
            return r == other.r && g == other.g && b == other.b;
        }

        bool operator!=(Color const& other) const
        {
            return !operator==(other);
        }
    };

    struct Colormap
    {
        Color colors[colormapSize];

        Color const& operator[](int i) const
        {
            return colors[i];
        }

        Color& operator[](int i)
        {
            return colors[i];
        }

        bool operator==(Colormap const& other) const
        {
            for (int i = 0; i < colormapSize; ++i)
            {
                if (colors[i] != other.colors[i])
                {
                    return false;
                }
            }
            return true;
        }

        bool operator!=(Colormap const& other) const
        {
            return !operator==(other);
        }
    };

    inline bool hasFlicSignature(uint8 const* data, usize size)
    {
        if (size < 6)
        {
            return false;
        }

        uint16 const magic = *reinterpret_cast<uint16 const*>(data + 4);

        return (magic == fliMagicNumber || magic == flcMagicNumber);
    }

    inline constexpr int getWidth(Header const& header)
    {
        return static_cast<int>(header.width);
    }

    inline constexpr int getHeight(Header const& header)
    {
        return static_cast<int>(header.height);
    }

    inline constexpr int getFrameCount(Header const& header)
    {
        return static_cast<int>(header.frames);
    }

    inline constexpr int getSpeed(Header const& header)
    {
        return static_cast<int>(header.speed);
    }
}
