#include "Mosaic/Builtins/Decoders/BinaryDecoder.hpp"

#include "Mosaic/Storage/Stream.hpp"

namespace Mosaic
{
    ErrorResult<Data::DecoderError> BinaryDecoder::decode()
    {
        bytes.removeAll();

        auto& dataSource = getSource();

        if (dataSource.stream == nullptr || !dataSource.stream->canRead())
        {
            return Data::DecoderError::InvalidData;
        }

        fileSize = dataSource.stream->getLength();
        if (fileSize < 0)
        {
            return Data::DecoderError::InvalidData;
        }

        if (static_cast<usize>(fileSize) > smallFileThreshold)
        {
            isLargeFile = true;
            fileStream = dataSource.stream;
        }
        else if (fileSize > 0)
        {
            bytes.resize(static_cast<usize>(fileSize));
            dataSource.stream->seek(0, StreamSeekOrigin::Begin);
            usize const bytesRead = dataSource.stream->read(bytes.asMutablePointer(), bytes.getCount());
            bytes.resize(bytesRead);
        }

        return makeSuccess<Data::DecoderError>();
    }

    usize BinaryDecoder::readChunk(int64 offset, uint8* buffer, usize size) const
    {
        if (!isLargeFile || fileStream == nullptr || !fileStream->canRead() || !fileStream->canSeek())
        {
            return 0;
        }

        if (offset < 0 || offset >= fileSize)
        {
            return 0;
        }

        if (!fileStream->seek(offset, StreamSeekOrigin::Begin))
        {
            return 0;
        }

        int64 const remainingBytes = fileSize - offset;
        usize const bytesToRead = static_cast<usize>(std::min<int64>(static_cast<int64>(size), remainingBytes));

        return fileStream->read(buffer, bytesToRead);
    }
}

