#pragma once

#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/Data/ArchiveDecoder.hpp"

namespace Mosaic
{
    class LzmaDecoder final : public ArchiveDecoder
    {
    private:
        mutable Data::Archive archive;
        mutable SharedPtr<Stream> sourceStream;

    public:
        ErrorResult<Data::DecoderError> decode() override;

        void close();

        Data::Archive const* getArchive() const override;
        Data::DataSource getEntry(String const& entryPath) const override;

        Vector<Data::ArchiveEntry> getEntries(String const& dirPath = String()) const;

        bool readEntryData(String const& entryPath, Vector<uint8>& out) const;

        SharedPtr<Stream> createEntryStream(String const& entryPath) const;

        Data::DataSource createDataSource(String const& entryPath) const;
    };
}
