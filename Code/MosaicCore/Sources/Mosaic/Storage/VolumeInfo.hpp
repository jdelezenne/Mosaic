#pragma once

#include "Mosaic/Core/TypeInfo/TypeInfo.hpp"

namespace Mosaic
{
    struct VolumeInfo final
    {
        enum class Type
        {
            Unknown,
            Fixed,
            Removable,
            Network,
            CDROM,
            RAM,
        };

        Type type = Type::Unknown;
        String id;
        String label;
        String fileSystem;
        uint64 totalSize = 0;
        uint64 freeSize = 0;
        uint64 usedSize = 0;

        String getDisplayPath() const
        {
#if defined(MOSAIC_PLATFORM_WINDOWS)
            return id + ":\\";
#else
            return id;
#endif
        }

        double getUsedPercentage() const
        {
            if (totalSize == 0)
            {
                return 0.0;
            }

            return static_cast<double>(usedSize) / static_cast<double>(totalSize) * 100.0;
        }

        MOSAIC_TYPE_INFO(VolumeInfo)
        MOSAIC_FIELD(type)
        MOSAIC_FIELD(id)
        MOSAIC_FIELD(label)
        MOSAIC_FIELD(fileSystem)
        MOSAIC_FIELD(totalSize)
        MOSAIC_FIELD(freeSize)
        MOSAIC_FIELD(usedSize)
        MOSAIC_PROPERTY_READONLY(getDisplayPath)
        MOSAIC_PROPERTY_READONLY(getUsedPercentage)
    };
}
