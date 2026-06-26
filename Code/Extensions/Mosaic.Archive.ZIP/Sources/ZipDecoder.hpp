#pragma once

#include "Mosaic/Builtins/Data/Archive.hpp"
#include "Mosaic/Core/HashMap.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/Data/ArchiveDecoder.hpp"
#include "Mosaic/Storage/Stream.hpp"

namespace Mosaic::Archive::Zip
{
    class ZipDecoder final : public ArchiveDecoder
    {
    private:
        struct EntryIndex final
        {
            uint64 localHeaderOffset = 0;
            uint64 compressedSize = 0;
            uint64 uncompressedSize = 0;
            uint32 crc32 = 0;
            uint16 compressionMethod = 0;
            uint16 generalPurposeFlags = 0;
            bool isDirectory = false;
        };

        mutable Data::Archive archive;
        mutable HashMap<String, EntryIndex> indexByPath;

    public:
        ErrorResult<Data::DecoderError> decode() override;

        Vector<Data::ArchiveEntry> getEntries(String const& dirPath = String()) const;

        SharedPtr<Stream> createEntryStream(String const& entryPath) const;

        Data::DataSource createDataSource(String const& entryPath) const;

        Data::Archive const* getArchive() const override
        {
            return &archive;
        }

        Data::DataSource getEntry(String const& entryPath) const override
        {
            return createDataSource(entryPath);
        }
    };
}
