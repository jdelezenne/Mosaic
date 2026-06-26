#pragma once

#include "Mosaic/Data/ArchiveDecoder.hpp"
#include "Mosaic/Storage/Stream.hpp"

namespace Mosaic
{
    class IsoArchiveDecoder final : public ArchiveDecoder
    {
    private:
        mutable std::shared_ptr<Stream> sourceStream;
        mutable Data::Archive archive;

    public:
        ErrorResult<Data::DecoderError> decode() override;

        void close();

        Data::Archive const* getArchive() const override;
        Data::DataSource getEntry(String const& entryPath) const override;

        Vector<Data::ArchiveEntry> getEntries(String const& dirPath = {}) const;

        bool readEntryData(String const& entryPath, Vector<uint8>& out) const;

        std::shared_ptr<Stream> createEntryStream(String const& entryPath) const;

        Data::DataSource createDataSource(String const& entryPath) const;
    };
}
