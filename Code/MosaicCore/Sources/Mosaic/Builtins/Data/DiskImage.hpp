#pragma once

#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Core/TypeInfo/TypeInfo.hpp"
#include "Mosaic/Core/Types.hpp"
#include "Mosaic/Core/Foundation.hpp"

namespace Mosaic::Data
{
    enum class DiskTrackType : uint8
    {
        Data = 0,
        Audio = 1,
    };

    struct DiskTrack final
    {
        uint32 number = 1;
        DiskTrackType type = DiskTrackType::Data;
        uint32 sectorSize = 2048;
        uint64 sectorCount = 0;

        MOSAIC_TYPE_INFO(DiskTrack)
        MOSAIC_FIELD(number)
        MOSAIC_FIELD(type)
        MOSAIC_FIELD(sectorSize)
        MOSAIC_FIELD(sectorCount)
    };

    struct DiskImage final
    {
        Vector<DiskTrack> tracks;

        MOSAIC_TYPE_INFO(DiskImage)
        MOSAIC_FIELD(tracks)
    };
}
