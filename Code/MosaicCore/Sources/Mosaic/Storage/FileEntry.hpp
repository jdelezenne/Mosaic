#pragma once

#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Core/TypeInfo/TypeInfo.hpp"

#include <chrono>
#include <variant>

namespace Mosaic
{
    enum class FileSystemType
    {
        Platform,
        Archive,
        DiskImage,
    };

    enum class EntryType
    {
        Unknown,
        Volume,
        Regular,
        Directory,
        SymbolicLink,
    };

    struct RootEntry final
    {
        FileSystemType kind = FileSystemType::Platform;
        String name;
        String path;

        MOSAIC_TYPE_INFO(RootEntry)
        MOSAIC_FIELD(kind)
        MOSAIC_FIELD(name)
        MOSAIC_FIELD(path)
    };

    struct FileAttributes final
    {
        bool isReadOnly = false;
        bool isHidden = false;
        bool isSystem = false;
        bool isArchive = false;
        bool isCompressed = false;
        bool isEncrypted = false;

        MOSAIC_TYPE_INFO(FileAttributes)
        MOSAIC_FIELD(isReadOnly)
        MOSAIC_FIELD(isHidden)
        MOSAIC_FIELD(isSystem)
        MOSAIC_FIELD(isArchive)
        MOSAIC_FIELD(isCompressed)
        MOSAIC_FIELD(isEncrypted)
    };

    struct ArchiveEntryExtras final
    {
        uint64 compressedSize = 0;
        uint64 uncompressedSize = 0;
        String compressionMethod;
    };

    struct DiskImageEntryExtras final
    {
    };

    struct VolumeEntryExtras final
    {
        String id;
        String label;
        String fileSystem;
        uint64 totalSize = 0;
        uint64 freeSize = 0;
        uint64 usedSize = 0;
    };

    struct FileEntry final
    {
        FileSystemType kind = FileSystemType::Platform;
        EntryType type = EntryType::Unknown;
        String name;
        String path;

        String extension;
        uint64 size = 0;
        std::chrono::system_clock::time_point createdTime;
        std::chrono::system_clock::time_point modifiedTime;
        std::chrono::system_clock::time_point accessedTime;
        FileAttributes attributes;

        using EntryExtras = std::variant<std::monostate, VolumeEntryExtras, ArchiveEntryExtras, DiskImageEntryExtras>;
        EntryExtras extras = std::monostate{};

        bool isVolume() const
        {
            return type == EntryType::Volume;
        }

        bool isDirectory() const
        {
            return type == EntryType::Directory;
        }

        bool isRegularFile() const
        {
            return type == EntryType::Regular;
        }

        MOSAIC_TYPE_INFO(FileEntry)
        MOSAIC_FIELD(kind)
        MOSAIC_FIELD(type)
        MOSAIC_FIELD(name)
        MOSAIC_FIELD(path)
        MOSAIC_FIELD(extension)
        MOSAIC_FIELD(size)
        MOSAIC_FIELD(createdTime)
        MOSAIC_FIELD(modifiedTime)
        MOSAIC_FIELD(accessedTime)
        MOSAIC_FIELD(attributes)
        MOSAIC_PROPERTY_READONLY(isDirectory)
        MOSAIC_PROPERTY_READONLY(isRegularFile)
    };
}
