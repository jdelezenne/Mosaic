#pragma once

#include "Mosaic/Core/Types.hpp"

namespace Mosaic::Palettes::Ase
{
    constexpr uint32 aseSignature = 0x41534546;

    constexpr uint16 blockTypeColorGroup = 0xC001;
    constexpr uint16 blockTypeColorEntry = 0x0001;

    constexpr uint32 colorSpaceRgb = 0x52474220;
    constexpr uint32 colorSpaceCmyk = 0x434D594B;
    constexpr uint32 colorSpaceLab = 0x4C414220;
    constexpr uint32 colorSpaceGray = 0x47726179;

    constexpr uint16 colorTypeGlobal = 0x0000;
    constexpr uint16 colorTypeSpot = 0x0001;
    constexpr uint16 colorTypeNormal = 0x0002;

#pragma pack(push, 1)
    struct AseHeader final
    {
        uint32 signature;
        uint16 versionMajor;
        uint16 versionMinor;
        uint32 blockCount;
    };
#pragma pack(pop)
}
