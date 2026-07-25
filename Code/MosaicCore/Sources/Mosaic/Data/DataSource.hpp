#pragma once

#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Storage/Stream.hpp"

#include <variant>

namespace Mosaic::Data
{
    enum class ResourceKind
    {
        File,
        Url,
        Archive,
        Disk,
    };

    struct FileLocation final
    {
        String absolutePath;
    };

    struct UrlLocation final
    {
        String url;
    };

    struct ArchiveLocation final
    {
        uint64 baseResourceId = 0;
        String entryPath;
    };

    struct DiskLocation final
    {
        int64 partitionIndex = -1;
        String partitionGuid;
        String volumeLabel;
        String fileSystemPath;
    };

    using ResourcePayload = std::variant<FileLocation, UrlLocation, ArchiveLocation, DiskLocation>;

    struct ResourceLocation final
    {
        ResourceKind kind{};
        ResourcePayload value{};
    };

    struct DataSource final
    {
        SharedPtr<Stream> stream;
        ResourceLocation location;
    };
}
