#pragma once

#include "Mosaic/Core/Optional.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Types.hpp"
#include "Mosaic/Data/DataLocator.hpp"

#include <variant>

namespace Mosaic::Data
{
    enum class LocatorKind2
    {
        File,
        Url,
        Archive,
        Disk,
    };

    using LocatorId = uint64;

    struct FileLocator final
    {
        String absolutePath;

        MOSAIC_TYPE_INFO(FileLocator)
        MOSAIC_FIELD(absolutePath)
    };

    struct UrlLocator final
    {
        String url;
        Optional<String> etag;
        Optional<String> lastModified;

        MOSAIC_TYPE_INFO(UrlLocator)
        MOSAIC_FIELD(url)
        MOSAIC_FIELD(etag)
        MOSAIC_FIELD(lastModified)
    };

    struct ArchiveLocator final
    {
        String entryPath;

        MOSAIC_TYPE_INFO(ArchiveLocator)
        MOSAIC_FIELD(entryPath)
    };

    struct DiskLocator final
    {
        int64 partitionIndex = -1;
        String partitionGuid;
        String volumeLabel;
        String fileSystemPath;

        MOSAIC_TYPE_INFO(DiskLocator)
        MOSAIC_FIELD(partitionIndex)
        MOSAIC_FIELD(partitionGuid)
        MOSAIC_FIELD(volumeLabel)
        MOSAIC_FIELD(fileSystemPath)
    };

    using LocatorPayload = std::variant<FileLocator, UrlLocator, ArchiveLocator, DiskLocator>;

    struct LocatorSource final
    {
        LocatorId id = 0;
        Optional<LocatorId> parentId;
        LocatorKind kind = LocatorKind::File;
        LocatorPayload payload{FileLocator{}};

        MOSAIC_TYPE_INFO(LocatorSource)
        MOSAIC_FIELD(id)
        MOSAIC_FIELD(parentId)
        MOSAIC_FIELD(kind)
        MOSAIC_FIELD(payload)
    };
}


