#include "Mosaic/Storage/FileEntry.hpp"
#include "Mosaic/Core/TypeInfo/TypeMacros.hpp"

namespace Mosaic
{
    MOSAIC_ENUM_TYPE(FileSystemType)
    MOSAIC_ENUM_VALUE(FileSystemType, Platform)
    MOSAIC_ENUM_VALUE(FileSystemType, Archive)
    MOSAIC_ENUM_VALUE(FileSystemType, DiskImage)

    MOSAIC_ENUM_TYPE(EntryType)
    MOSAIC_ENUM_VALUE(EntryType, Unknown)
    MOSAIC_ENUM_VALUE(EntryType, Volume)
    MOSAIC_ENUM_VALUE(EntryType, Regular)
    MOSAIC_ENUM_VALUE(EntryType, Directory)
    MOSAIC_ENUM_VALUE(EntryType, SymbolicLink)
}


