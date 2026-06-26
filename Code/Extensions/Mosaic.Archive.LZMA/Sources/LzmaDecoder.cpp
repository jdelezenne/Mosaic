#include "LzmaDecoder.hpp"

#include "Mosaic/Builtins/Data/Archive.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Data/DataSource.hpp"
#include "Mosaic/Storage/MemoryStream.hpp"

extern "C"
{
#include <LzmaLib.h>
}

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(LzmaDecoder)

    ErrorResult<Data::DecoderError> LzmaDecoder::decode()
    {
        auto& source = getSource();
        sourceStream = source.stream;
        if (sourceStream == nullptr)
        {
            return Data::DecoderError::InvalidData;
        }

        archive.entries.removeAll();
        uint64 const size = static_cast<uint64>(std::max<int64>(0, sourceStream->getLength()));
        archive.entries.append(Data::ArchiveEntry{
            .path = "content",
            .isDirectory = false,
            .size = size,
            .compressedSize = size,
        });

        return makeSuccess<Data::DecoderError>();
    }

    void LzmaDecoder::close()
    {
        sourceStream.reset();
        archive.entries.removeAll();
    }

    Data::Archive const* LzmaDecoder::getArchive() const
    {
        return &archive;
    }

    Data::DataSource LzmaDecoder::getEntry(String const& entryPath) const
    {
        return createDataSource(entryPath);
    }

    Vector<Data::ArchiveEntry> LzmaDecoder::getEntries(String const& /*dirPath*/) const
    {
        return archive.entries;
    }

    bool LzmaDecoder::readEntryData(String const& entryPath, Vector<uint8>& out) const
    {
        if (entryPath != "content" || sourceStream == nullptr)
        {
            return false;
        }

        Stream& fs = *sourceStream;
        int64 const length = fs.getLength();
        if (length <= 0)
        {
            return false;
        }

        int64 const saved = fs.getPosition();
        if (!fs.seek(0, StreamSeekOrigin::Begin))
        {
            return false;
        }

        Vector<uint8> input;
        input.resize(static_cast<usize>(length));
        bool const ok = fs.read(input.asMutablePointer(), input.getCount()) == input.getCount();
        fs.seek(saved, StreamSeekOrigin::Begin);
        if (!ok)
        {
            return false;
        }

        usize const headerSize = 13;
        if (input.getCount() < headerSize)
        {
            return false;
        }

        unsigned char const* props = input.asPointer();
        SizeT propsSize = 5;
        unsigned char const* inData = input.asPointer() + headerSize;
        SizeT inSize = static_cast<SizeT>(input.getCount() - headerSize);

        uint64 expectedUncompressed = 0;
        std::memcpy(&expectedUncompressed, input.asPointer() + 5, 8);

        SizeT outSize = static_cast<SizeT>(expectedUncompressed);
        if (outSize == 0 || outSize > (1ull << 32))
        {
            outSize = static_cast<SizeT>(inSize * 6);
        }
        out.resize(outSize);

        SizeT destLen = outSize;
        SizeT srcLen = inSize;
        int const res = LzmaUncompress(out.asMutablePointer(), &destLen, inData, &srcLen, props, propsSize);
        if (res != SZ_OK)
        {
            MOSAIC_LOG_ERROR("LZMA", "LzmaUncompress failed with code {}", res);
            return false;
        }
        out.resize(destLen);
        return true;
    }

    SharedPtr<Stream> LzmaDecoder::createEntryStream(String const& path) const
    {
        Vector<uint8> data;
        if (!readEntryData(path, data))
        {
            return nullptr;
        }
        return std::make_shared<MemoryStream>(std::move(data));
    }

    Data::DataSource LzmaDecoder::createDataSource(String const& path) const
    {
        auto stream = createEntryStream(path);
        if (stream == nullptr)
        {
            return {};
        }

        Data::DataSource ds;
        ds.stream = std::move(stream);
        return ds;
    }
}
