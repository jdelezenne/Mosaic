#pragma once

#include "Mosaic/Core/Types.hpp"

namespace Mosaic::DiskImage::Iso9660
{
    constexpr uint32 IsoSectorSize = 2048;

    constexpr uint32 PrimaryVolumeDescriptorSector = 16;

    constexpr uint8 VolumeDescriptorTypeBootRecord = 0;
    constexpr uint8 VolumeDescriptorTypePrimary = 1;
    constexpr uint8 VolumeDescriptorTypeSupplementary = 2;
    constexpr uint8 VolumeDescriptorTypePartition = 3;
    constexpr uint8 VolumeDescriptorTypeTerminator = 255;

    constexpr uint8 FileFlagHidden = 0x01;
    constexpr uint8 FileFlagDirectory = 0x02;
    constexpr uint8 FileFlagAssociated = 0x04;
    constexpr uint8 FileFlagRecord = 0x08;
    constexpr uint8 FileFlagProtection = 0x10;
    constexpr uint8 FileFlagMultiExtent = 0x80;

#pragma pack(push, 1)

    struct VolumeDescriptor final
    {
        uint8 type;
        char id[5];
        uint8 version;
        uint8 data[2041];
    };

    struct PrimaryVolumeDescriptor
    {
        uint8 type;
        char id[5];
        uint8 version;
        uint8 unused1;
        char systemId[32];
        char volumeId[32];
        uint8 unused2[8];
        uint32 volumeSpaceSizeLe;
        uint32 volumeSpaceSizeBe;
        uint8 unused3[32];
        uint16 volumeSetSizeLe;
        uint16 volumeSetSizeBe;
        uint16 volumeSequenceNumberLe;
        uint16 volumeSequenceNumberBe;
        uint16 logicalBlockSizeLe;
        uint16 logicalBlockSizeBe;
        uint32 pathTableSizeLe;
        uint32 pathTableSizeBe;
        uint32 lPathTable;
        uint32 optionalLPathTable;
        uint32 mPathTable;
        uint32 optionalMPathTable;
        uint8 rootDirectoryRecord[34];
        char volumeSetId[128];
        char publisherId[128];
        char dataPreparerId[128];
        char applicationId[128];
        char copyrightFileId[37];
        char abstractFileId[37];
        char bibliographicFileId[37];
        uint8 creationDate[17];
        uint8 modificationDate[17];
        uint8 expirationDate[17];
        uint8 effectiveDate[17];
        uint8 fileStructureVersion;
        uint8 reserved1;
        uint8 applicationUse[512];
        uint8 reserved2[653];
    };

    struct DirectoryRecord
    {
        uint8 length;
        uint8 extendedAttributeLength;
        uint32 extentLocationLe;
        uint32 extentLocationBe;
        uint32 dataLengthLe;
        uint32 dataLengthBe;
        uint8 recordingDate[7];
        uint8 fileFlags;
        uint8 fileUnitSize;
        uint8 interleaveGapSize;
        uint16 volumeSequenceNumberLe;
        uint16 volumeSequenceNumberBe;
        uint8 fileIdentifierLength;
        // fileIdentifier follows; padded to even length
    };

#pragma pack(pop)
}
