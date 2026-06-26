#pragma once

#include "Mosaic/Core/Types.hpp"

namespace Mosaic::Avi
{
    enum class FourCc : uint32
    {
        Riff = ('R') | ('I' << 8) | ('F' << 16) | ('F' << 24),
        Avix = ('A') | ('V' << 8) | ('I' << 16) | ('X' << 24),
        Avi = ('A') | ('V' << 8) | ('I' << 16) | (' ' << 24),
        List = ('L') | ('I' << 8) | ('S' << 16) | ('T' << 24),
        Hdrl = ('h') | ('d' << 8) | ('r' << 16) | ('l' << 24),
        Movi = ('m') | ('o' << 8) | ('v' << 16) | ('i' << 24),
        Avih = ('a') | ('v' << 8) | ('i' << 16) | ('h' << 24),
        Strl = ('s') | ('t' << 8) | ('r' << 16) | ('l' << 24),
        Strh = ('s') | ('t' << 8) | ('r' << 16) | ('h' << 24),
        Strf = ('s') | ('t' << 8) | ('r' << 16) | ('f' << 24),
        Vids = ('v') | ('i' << 8) | ('d' << 16) | ('s' << 24),
        Auds = ('a') | ('u' << 8) | ('d' << 16) | ('s' << 24),
        Idx1 = ('i') | ('d' << 8) | ('x' << 16) | ('1' << 24),
        Odml = ('o') | ('d' << 8) | ('m' << 16) | ('l' << 24),
        Dmlh = ('d') | ('m' << 8) | ('l' << 16) | ('h' << 24),
        Indx = ('i') | ('n' << 8) | ('d' << 16) | ('x' << 24),
    };

#pragma pack(push, 1)
    struct AviOldIndexEntry
    {
        uint32 chunkId;
        uint32 flags;
        uint32 offset;
        uint32 size;
    };

    struct AviOldIndex
    {
        uint32 id;      // 'idx1'
        uint32 size;
        // followed by entries
    };

    struct AviOdmlHeader
    {
        uint32 totalFrames;
    };

    struct AviStdIndexHeader
    {
        uint16 longsPerEntry;   // must be 2
        uint8 indexSubType;     // 0
        uint8 indexType;        // 0x01 (standard)
        uint32 entriesInUse;
        uint32 chunkId;         // stream chunk id, e.g., '00db'
        uint64 baseOffset;
        uint32 reserved3;
        // followed by entries of (offset, size)
    };

    struct AviSuperIndexHeader
    {
        uint16 longsPerEntry;   // must be 4
        uint8 indexSubType;     // 0
        uint8 indexType;        // 0x00 (super)
        uint32 entriesInUse;
        uint32 chunkId;
        uint32 reserved[3];
        // followed by entries: (offset, size, duration)
    };
    struct MainAviHeader
    {
        uint32 microSecPerFrame;
        uint32 maxBytesPerSec;
        uint32 paddingGranularity;
        uint32 flags;
        uint32 totalFrames;
        uint32 initialFrames;
        uint32 streams;
        uint32 suggestedBufferSize;
        uint32 width;
        uint32 height;
        uint32 reserved[4];
    };

    struct AviStreamHeader
    {
        uint32 fccType;
        uint32 fccHandler;
        uint32 flags;
        uint16 priority;
        uint16 language;
        uint32 initialFrames;
        uint32 scale;
        uint32 rate;
        uint32 start;
        uint32 length;
        uint32 suggestedBufferSize;
        uint32 quality;
        uint32 sampleSize;
        int16 left;
        int16 top;
        int16 right;
        int16 bottom;
    };

    struct BitmapInfoHeader
    {
        uint32 size;
        int32 width;
        int32 height;
        uint16 planes;
        uint16 bitCount;
        uint32 compression;
        uint32 sizeImage;
        int32 xPelsPerMeter;
        int32 yPelsPerMeter;
        uint32 clrUsed;
        uint32 clrImportant;
    };
#pragma pack(pop)

    static_assert(sizeof(AviOldIndexEntry) == 16);
    static_assert(sizeof(MainAviHeader) == 56);
    static_assert(sizeof(AviStreamHeader) == 56);
    static_assert(sizeof(BitmapInfoHeader) == 40);
}


