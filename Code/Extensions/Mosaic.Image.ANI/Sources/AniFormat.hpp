#pragma once

#include "Mosaic/Core/Types.hpp"

namespace Mosaic::Ani
{
#if defined(_MSC_VER)
#pragma pack(push, 1)
#else
#pragma pack(push)
#pragma pack(1)
#endif

    struct AniHeader
    {
        uint32 cbSizeOf;   // Size of this structure (in bytes)
        uint32 cFrames;    // Number of frames
        uint32 cSteps;     // Number of steps (sequence entries)
        uint32 cx;         // Width
        uint32 cy;         // Height
        uint32 cBitCount;  // Color depth
        uint32 cPlanes;    // Color planes
        uint32 jifRate;    // Default rate (jiffies per frame, 1/60th sec)
        uint32 flags;      // Flags
    };

#pragma pack(pop)

    static_assert(sizeof(AniHeader) == 36);

    constexpr usize aniHeaderLoopCountOffset = 28;

    constexpr uint32 flagIcon = 0x00000001u;
    constexpr uint32 flagSequence = 0x00000002u;
}


