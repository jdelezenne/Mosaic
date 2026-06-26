#pragma once

#include "Mosaic/Core/Types.hpp"

namespace Mosaic::Archive::Zip
{
    constexpr uint32 LocalFileHeaderSignature = 0x04034b50;
    constexpr uint32 DataDescriptorSignature = 0x08074b50;
    constexpr uint32 CentralDirectoryFileHeaderSignature = 0x02014b50;
    constexpr uint32 EndOfCentralDirectorySignature = 0x06054b50;
    constexpr uint32 Zip64EndOfCentralDirectorySignature = 0x06064b50;
    constexpr uint32 Zip64EndOfCentralDirectoryLocatorSignature = 0x07064b50;

    constexpr uint16 Zip64ExtraFieldId = 0x0001;
    constexpr uint16 NtfsExtraFieldId = 0x000a;
    constexpr uint16 ExtendedTimestampExtraFieldId = 0x5455;
    constexpr uint16 InfoZipUnixExtraFieldId = 0x7875;

    enum class CompressionMethod : uint16
    {
        Store = 0,
        Shrink = 1,
        Deflate = 8,
        Deflate64 = 9,
        BZip2 = 12,
        Lzma = 14,
        Ppmd = 98,
        WinZipAes = 99,
    };

    enum class GeneralPurposeFlag : uint16
    {
        Encrypted = 0x0001,
        UseCompressionOption1 = 0x0002,
        UseCompressionOption2 = 0x0004,
        DataDescriptorPresent = 0x0008,
        EnhancedDeflation = 0x0010,
        CompressedPatchedData = 0x0020,
        StrongEncryption = 0x0040,
        Utf8Names = 0x0800,
        MaskHeaderValues = 0x2000,
    };

#pragma pack(push, 1)

    struct LocalFileHeader
    {
        uint32 signature;
        uint16 versionNeeded;
        uint16 generalPurposeFlags;
        uint16 compressionMethod;
        uint16 lastModTimeDos;
        uint16 lastModDateDos;
        uint32 crc32;
        uint32 compressedSize;
        uint32 uncompressedSize;
        uint16 fileNameLength;
        uint16 extraFieldLength;
    };

    struct DataDescriptor32
    {
        uint32 crc32;
        uint32 compressedSize;
        uint32 uncompressedSize;
    };

    struct DataDescriptor32WithSig
    {
        uint32 signature;
        uint32 crc32;
        uint32 compressedSize;
        uint32 uncompressedSize;
    };

    struct DataDescriptor64
    {
        uint32 crc32;
        uint64 compressedSize;
        uint64 uncompressedSize;
    };

    struct DataDescriptor64WithSig
    {
        uint32 signature;
        uint32 crc32;
        uint64 compressedSize;
        uint64 uncompressedSize;
    };

    struct CentralDirectoryFileHeader
    {
        uint32 signature;
        uint16 versionMadeBy;
        uint16 versionNeeded;
        uint16 generalPurposeFlags;
        uint16 compressionMethod;
        uint16 lastModTimeDos;
        uint16 lastModDateDos;
        uint32 crc32;
        uint32 compressedSize;
        uint32 uncompressedSize;
        uint16 fileNameLength;
        uint16 extraFieldLength;
        uint16 fileCommentLength;
        uint16 diskNumberStart;
        uint16 internalFileAttributes;
        uint32 externalFileAttributes;
        uint32 localHeaderOffset;
    };

    struct EndOfCentralDirectory
    {
        uint32 signature;
        uint16 diskNumber;
        uint16 centralDirStartDisk;
        uint16 numEntriesOnDisk;
        uint16 totalEntries;
        uint32 centralDirSize;
        uint32 centralDirOffset;
        uint16 commentLength;
    };

    struct Zip64EndOfCentralDirectory
    {
        uint32 signature;
        uint64 sizeOfRecord;
        uint16 versionMadeBy;
        uint16 versionNeeded;
        uint32 diskNumber;
        uint32 centralDirStartDisk;
        uint64 numEntriesOnDisk;
        uint64 totalEntries;
        uint64 centralDirSize;
        uint64 centralDirOffset;
    };

    struct Zip64EndOfCentralDirectoryLocator
    {
        uint32 signature;
        uint32 zip64EocdStartDisk;
        uint64 zip64EocdOffset;
        uint32 totalDisks;
    };

    struct ExtraFieldHeader
    {
        uint16 headerId;
        uint16 dataSize;
    };

    struct Zip64ExtendedInformationExtraField
    {
        uint64 uncompressedSize;
        uint64 compressedSize;
        uint64 localHeaderOffset;
        uint32 diskNumberStart;
    };

#pragma pack(pop)

    static_assert(sizeof(LocalFileHeader) == 30);
    static_assert(sizeof(CentralDirectoryFileHeader) == 46);
    static_assert(sizeof(EndOfCentralDirectory) == 22);
    static_assert(sizeof(DataDescriptor32) == 12);
    static_assert(sizeof(DataDescriptor32WithSig) == 16);
    static_assert(sizeof(DataDescriptor64) == 20);
    static_assert(sizeof(DataDescriptor64WithSig) == 24);
}
