#include "HfsPlusArchiveDecoder.hpp"

#include "Mosaic/Builtins/Data/Archive.hpp"
#include "Mosaic/Data/DataSource.hpp"

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(HfsPlusArchiveDecoder)

    ErrorResult<Data::DecoderError> HfsPlusArchiveDecoder::decode()
    {
        auto& source = getSource();
        sourceStream = source.stream;
        if (sourceStream == nullptr)
        {
            return Data::DecoderError::InvalidData;
        }
        archive.entries.removeAll();
        return makeSuccess<Data::DecoderError>();
    }

    void HfsPlusArchiveDecoder::close()
    {
        sourceStream.reset();
        archive.entries.removeAll();
    }

    Data::Archive const* HfsPlusArchiveDecoder::getArchive() const
    {
        return &archive;
    }

    Data::DataSource HfsPlusArchiveDecoder::getEntry(String const& entryPath) const
    {
        return createDataSource(entryPath);
    }

    Vector<Data::ArchiveEntry> HfsPlusArchiveDecoder::getEntries(String const& /*dirPath*/) const
    {
        return archive.entries;
    }

    bool HfsPlusArchiveDecoder::readEntryData(String const& /*entryPath*/, Vector<uint8>& out) const
    {
        out.removeAll();
        return false;
    }

    SharedPtr<Stream> HfsPlusArchiveDecoder::createEntryStream(String const& /*entryPath*/) const
    {
        return nullptr;
    }

    Data::DataSource HfsPlusArchiveDecoder::createDataSource(String const& entryPath) const
    {
        auto stream = createEntryStream(entryPath);
        if (stream == nullptr)
        {
            return {};
        }

        Data::DataSource ds;
        ds.stream = std::move(stream);
        return ds;
    }
}
