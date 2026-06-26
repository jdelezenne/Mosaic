#pragma once

#include "Mosaic/Data/ArchiveDecoder.hpp"

struct archive;

namespace Mosaic
{
    class LibArchiveDecoder final : public ArchiveDecoder
    {
    private:
        mutable String archivePath;
        mutable Data::Archive archive;

    public:
        ErrorResult<Data::DecoderError> decode() override;

        void close();

        Data::Archive const* getArchive() const override;
        Data::DataSource getEntry(String const& entryPath) const override;

        Vector<Data::ArchiveEntry> getEntries(String const& dirPath = String()) const;

        bool readEntryData(String const& entryPath, Vector<uint8>& out) const;

        std::shared_ptr<Stream> createEntryStream(String const& entryPath) const;

        Data::DataSource createDataSource(String const& entryPath) const;
    };
}
