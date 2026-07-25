#pragma once

#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Core/TypeInfo/TypeInfo.hpp"
#include "Mosaic/Core/Types.hpp"
#include "Mosaic/Core/Foundation.hpp"

#include <chrono>

namespace Mosaic::Data
{
    struct ArchiveEntry final
    {
        String path;
        bool isDirectory = false;
        bool isSymlink = false;
        uint64 size = 0;
        uint64 compressedSize = 0;
        uint32 crc32 = 0;
        uint16 compressionMethod = 0;
        uint32 mode = 0;
        std::chrono::system_clock::time_point modifiedTime{};
        std::chrono::system_clock::time_point accessedTime{};
        std::chrono::system_clock::time_point createdTime{};

        MOSAIC_TYPE_INFO(ArchiveEntry)
        MOSAIC_FIELD(path)
        MOSAIC_FIELD(isDirectory)
        MOSAIC_FIELD(isSymlink)
        MOSAIC_FIELD(size)
        MOSAIC_FIELD(compressedSize)
        MOSAIC_FIELD(crc32)
        MOSAIC_FIELD(compressionMethod)
        MOSAIC_FIELD(mode)
        MOSAIC_FIELD(modifiedTime)
        MOSAIC_FIELD(accessedTime)
        MOSAIC_FIELD(createdTime)
    };

    struct Archive final
    {
        Vector<ArchiveEntry> entries;

        MOSAIC_TYPE_INFO(Archive)
        MOSAIC_FIELD(entries)
    };
}
