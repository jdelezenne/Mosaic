#pragma once

#include "Mosaic/Core/Types.hpp"

namespace Mosaic::Pict
{
    inline constexpr uint32 HeaderSize = 512u;
    inline constexpr uint16 Version1Opcode = 0x0011;
    inline constexpr uint16 Version2Opcode = 0x0C00;
    inline constexpr uint16 EndOpcode = 0x00FF;
    
    inline constexpr uint16 OpExtendedV2 = 0xFFFE;

    inline constexpr uint16 OpBitsRect = 0x0090;
    inline constexpr uint16 OpBitsRgn = 0x0091;
    inline constexpr uint16 OpPackBitsRect = 0x0098;
    inline constexpr uint16 OpPackBitsRgn = 0x0099;
    inline constexpr uint16 OpDirectBitsRect = 0x009A;
    inline constexpr uint16 OpDirectBitsRgn = 0x009B;
    inline constexpr uint16 OpCompressedQuickTime = 0x8200;

    inline constexpr uint16 OpClipRgn = 0x0001;
    inline constexpr uint16 OpBkPat = 0x0002;
    inline constexpr uint16 OpPnPat = 0x0009;
    inline constexpr uint16 OpFillPat = 0x000A;

    enum class PictVersion : uint16
    {
        Version1 = 1,
        Version2 = 2,
    };

    enum class PackType : uint16
    {
        Default = 0,
        NoPacking = 1,
        RemovePadBytes = 2,
        RunLengthEncoding = 3,
        RunLengthEncodingWithScanLines = 4,
    };

    struct Rect final
    {
        int16 top = 0;
        int16 left = 0;
        int16 bottom = 0;
        int16 right = 0;

        int16 width() const
        {
            return static_cast<int16>(right - left);
        }

        int16 height() const
        {
            return static_cast<int16>(bottom - top);
        }
    };

    struct PixMap final
    {
        uint32 baseAddr = 0;
        uint16 rowBytes = 0;
        Rect bounds;
        uint16 pmVersion = 0;
        uint16 packType = 0;
        uint32 packSize = 0;
        uint32 hRes = 0;
        uint32 vRes = 0;
        uint16 pixelType = 0;
        uint16 pixelSize = 0;
        uint16 cmpCount = 0;
        uint16 cmpSize = 0;
        uint32 planeBytes = 0;
        uint32 pmTable = 0;
        uint32 pmReserved = 0;
    };

#if defined(_MSC_VER)
#pragma pack(push, 1)
#else
#pragma pack(push)
#pragma pack(1)
#endif

    struct FileHeader
    {
        uint8 reserved[512];
    };

    struct PictHeader
    {
        uint16 pictSize;
        int16 top;
        int16 left;
        int16 bottom;
        int16 right;
    };

#pragma pack(pop)

    static_assert(sizeof(FileHeader) == 512, "Pict::FileHeader must be 512 bytes");
    static_assert(sizeof(PictHeader) == 10, "Pict::PictHeader must be 10 bytes");

    inline constexpr int getWidth(PictHeader const& header)
    {
        return static_cast<int>(header.right - header.left);
    }

    inline constexpr int getHeight(PictHeader const& header)
    {
        return static_cast<int>(header.bottom - header.top);
    }

    inline bool hasPictSignature(uint8 const* data, usize size)
    {
        if (size < HeaderSize + sizeof(PictHeader))
        {
            return false;
        }

        uint8 const* pictData = data + HeaderSize;
        uint16 const pictSize = (static_cast<uint16>(pictData[0]) << 8) | pictData[1];

        if (pictSize == 0)
        {
            return false;
        }

        if (size >= HeaderSize + sizeof(PictHeader) + 2)
        {
            usize offset = HeaderSize + sizeof(PictHeader);
            uint16 const opcode = (static_cast<uint16>(data[offset]) << 8) | data[offset + 1];

            if (opcode == Version1Opcode || opcode == Version2Opcode)
            {
                return true;
            }
        }

        return false;
    }

    inline uint16 readBigEndianUInt16(uint8 const* data)
    {
        return (static_cast<uint16>(data[0]) << 8) | data[1];
    }

    inline int16 readBigEndianInt16(uint8 const* data)
    {
        return static_cast<int16>((static_cast<uint16>(data[0]) << 8) | data[1]);
    }

    inline uint32 readBigEndianUInt32(uint8 const* data)
    {
        return (static_cast<uint32>(data[0]) << 24) |
               (static_cast<uint32>(data[1]) << 16) |
               (static_cast<uint32>(data[2]) << 8) |
               static_cast<uint32>(data[3]);
    }

    inline void writeBigEndianUInt16(uint8* data, uint16 value)
    {
        data[0] = static_cast<uint8>((value >> 8) & 0xFF);
        data[1] = static_cast<uint8>(value & 0xFF);
    }
}
