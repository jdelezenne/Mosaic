#pragma once

#include "Mosaic/Core/Types.hpp"

namespace Mosaic::Icns
{
    // Magic 'icns' (0x69 0x63 0x6E 0x73), big-endian length fields
    inline constexpr uint32 icnsSignature = 0x69636E73u; // 'icns'

#if defined(_MSC_VER)
#pragma pack(push, 1)
#else
#pragma pack(push)
#pragma pack(1)
#endif

    struct FileHeader
    {
        uint32 magic;   // 'icns' big-endian
        uint32 length;  // total file length, big-endian
    };

    struct ElementHeader
    {
        uint32 type;    // OSType, big-endian
        uint32 length;  // element length including header, big-endian
    };

#pragma pack(pop)

    enum class ElementType : uint32
    {
        Icon = 0x49434F4Eu,     // 'ICON' 32x32 1-bit
        IcnHash = 0x49434E23u,  // 'ICN#'
        IcmHash = 0x69636D23u,  // 'icm#'
        IcsHash = 0x69637323u,  // 'ics#'
        Ics4 = 0x69637334u,     // 'ics4'
        Ics8 = 0x69637338u,     // 'ics8'
        Is32 = 0x69733332u,     // 'is32'
        S8mk = 0x73386D6Bu,     // 's8mk'
        Icl4 = 0x69636C34u,     // 'icl4'
        Icl8 = 0x69636C38u,     // 'icl8'
        Il32 = 0x696C3332u,     // 'il32'
        L8mk = 0x6C386D6Bu,     // 'l8mk'
        IchHash = 0x69636823u,  // 'ich#'
        Ich4 = 0x69636834u,     // 'ich4'
        Ich8 = 0x69636838u,     // 'ich8'
        Ih32 = 0x69683332u,     // 'ih32'
        H8mk = 0x68386D6Bu,     // 'h8mk'
        It32 = 0x69743332u,     // 'it32'
        T8mk = 0x74386D6Bu,     // 't8mk'

        Icp4 = 0x69637034u,     // 16x16 (PNG/J2K/ARGB)
        Icp5 = 0x69637035u,     // 32x32
        Icp6 = 0x69637036u,     // 48x48
        Ic07 = 0x69633037u,     // 128x128
        Ic08 = 0x69633038u,     // 256x256
        Ic09 = 0x69633039u,     // 512x512
        Ic10 = 0x69633130u,     // 1024x1024
        Ic11 = 0x69633131u,     // 32x32@2x
        Ic12 = 0x69633132u,     // 64x64@2x
        Ic13 = 0x69633133u,     // 256x256@2x
        Ic14 = 0x69633134u,     // 512x512@2x

        Ic04 = 0x69633034u,     // 16x16 ARGB
        Ic05 = 0x69633035u,     // 32x32 ARGB
        Icsb = 0x69637362u,     // 18x18 ARGB
        IcsB = 0x69637342u,     // 36x36 PNG/J2K
    };

    struct ElementView
    {
        uint32 typeBE;
        uint32 lengthBE;
        uint8 const* payload;
        usize payloadSize;
    };
}
