#include "XzDecoder.hpp"

#include "Mosaic/Builtins/Data/Archive.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Data/DataSource.hpp"
#include "Mosaic/Storage/MemoryStream.hpp"

extern "C"
{
#include <Xz.h>
#include <XzCrc64.h>
}

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(XzDecoder)

    ErrorResult<Data::DecoderError> XzDecoder::decode()
    {
        auto& source = getSource();
        sourceStream = source.stream;
        if (sourceStream == nullptr)
        {
            return Data::DecoderError::InvalidData;
        }

        archive.entries.removeAll();
        uint64 const compressed = static_cast<uint64>(std::max<int64>(0, sourceStream->getLength()));
        archive.entries.append(Data::ArchiveEntry{
            .path = "content",
            .isDirectory = false,
            .size = 0,
            .compressedSize = compressed,
        });

        return makeSuccess<Data::DecoderError>();
    }

    void XzDecoder::close()
    {
        sourceStream.reset();
        archive.entries.removeAll();
    }

    Data::Archive const* XzDecoder::getArchive() const
    {
        return &archive;
    }

    Data::DataSource XzDecoder::getEntry(String const& entryPath) const
    {
        return createDataSource(entryPath);
    }

    Vector<Data::ArchiveEntry> XzDecoder::getEntries(String const& /*dirPath*/) const
    {
        return archive.entries;
    }

    bool XzDecoder::readEntryData(String const& entryPath, Vector<uint8>& out) const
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

        Crc64GenerateTable();

        CXzUnpacker state;
        XzUnpacker_Construct(&state, nullptr);

        SizeT outCap = input.getCount() * 6 + 65536;
        out.resize(outCap);
        SizeT outPos = 0;
        SizeT inPos = 0;

        ECoderStatus status = CODER_STATUS_NOT_FINISHED;
        int finished = 0;

        while (!finished)
        {
            SizeT inSize = static_cast<SizeT>(input.getCount() - inPos);
            SizeT outSize = static_cast<SizeT>(out.getCount() - outPos);
            SRes const res = XzUnpacker_Code(&state, out.asMutablePointer() + outPos, &outSize, input.asPointer() + inPos, &inSize, 0, CODER_FINISH_ANY, &status);
            if (res != SZ_OK)
            {
                MOSAIC_LOG_ERROR("XZ", "XzUnpacker_Code failed with {}", res);
                XzUnpacker_Free(&state);
                return false;
            }
            inPos += inSize;
            outPos += outSize;
            if (status == CODER_STATUS_FINISHED_WITH_MARK)
            {
                finished = 1;
            }

            if (outPos == out.getCount())
            {
                out.resize(out.getCount() * 2);
            }

            if (inPos == input.getCount() && status != CODER_STATUS_FINISHED_WITH_MARK)
            {
                break;
            }
        }

        XzUnpacker_Free(&state);
        out.resize(outPos);
        return outPos > 0;
    }

    SharedPtr<Stream> XzDecoder::createEntryStream(String const& path) const
    {
        Vector<uint8> data;
        if (!readEntryData(path, data))
        {
            return nullptr;
        }
        return std::make_shared<MemoryStream>(std::move(data));
    }

    Data::DataSource XzDecoder::createDataSource(String const& path) const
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
