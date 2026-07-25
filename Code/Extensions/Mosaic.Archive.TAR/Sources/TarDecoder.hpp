#pragma once

#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Data/ArchiveDecoder.hpp"
#include "Mosaic/Storage/Stream.hpp"

namespace Mosaic
{
    class TarDecoder final : public ArchiveDecoder
    {
    private:
        mutable SharedPtr<Stream> sourceStream;
        mutable SharedPtr<Stream> workingStream; // may point to decompressed memory stream
        mutable Data::Archive archive;

    public:
        ErrorResult<Data::DecoderError> decode() override;

        Data::Archive const* getArchive() const override
        {
            return &archive;
        }

        Data::DataSource getEntry(String const& entryPath) const override;

        Vector<Data::ArchiveEntry> getEntries(String const& dirPath = String()) const;

        bool readEntryData(String const& entryPath, Vector<uint8>& out) const;

        SharedPtr<Stream> createEntryStream(String const& entryPath) const;

        Data::DataSource createDataSource(String const& entryPath) const;
    };
}
