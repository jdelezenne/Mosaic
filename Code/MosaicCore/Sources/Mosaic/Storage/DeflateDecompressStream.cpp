#include "Mosaic/Storage/DeflateDecompressStream.hpp"

#include <cstring>

namespace Mosaic
{

    DeflateDecompressStream::DeflateDecompressStream(SharedPtr<Stream> base, int64 offset, int64 length, bool raw, Optional<int64> knownUncomp)
        : baseStream(std::move(base))
        , compressedOffset(offset)
        , compressedLength(length)
        , rawDeflate(raw)
    {
        if (knownUncomp.hasValue())
        {
            knownUncompressedLength = knownUncomp.getValue();
        }
    }

    usize DeflateDecompressStream::read(void* buffer, usize size)
    {
        if (size == 0)
        {
            return 0;
        }

        if (baseStream == nullptr)
        {
            return 0;
        }

        if (!initialized)
        {
            std::memset(&zlibStream, 0, sizeof(z_stream));

            int64 const maxChunk = static_cast<int64>(64) * static_cast<int64>(1024);
            int64 const floorChunk = static_cast<int64>(4) * static_cast<int64>(1024);
            int64 desired = (compressedLength > 0) ? std::min<int64>(compressedLength, maxChunk) : maxChunk;
            if (desired < floorChunk)
            {
                desired = floorChunk;
            }

            inputBuffer.resize(static_cast<usize>(desired));

            int windowBits = rawDeflate ? -MAX_WBITS : MAX_WBITS;
            int result = inflateInit2(&zlibStream, windowBits);
            if (result != Z_OK)
            {
                return 0;
            }

            zlibStream.next_in = nullptr;
            zlibStream.avail_in = 0;
            initialized = true;
        }

        if (finished)
        {
            return 0;
        }

        zlibStream.next_out = reinterpret_cast<Bytef*>(buffer);
        zlibStream.avail_out = static_cast<uInt>(size);

        while (zlibStream.avail_out > 0 && !finished)
        {
            if (zlibStream.avail_in == 0)
            {
                if (compressedRead == 0 && compressedOffset != 0)
                {
                    baseStream->seek(compressedOffset, StreamSeekOrigin::Begin);
                }

                usize const toFill = inputBuffer.getCount();
                usize const remaining = (compressedLength > 0) ? static_cast<usize>(std::max<int64>(0, compressedLength - compressedRead)) : toFill;
                usize const request = std::min(toFill, remaining);
                usize const got = request > 0 ? baseStream->read(inputBuffer.asMutablePointer(), request) : 0;

                if (got == 0)
                {
                    finished = true;
                    break;
                }

                compressedRead += static_cast<int64>(got);
                zlibStream.next_in = reinterpret_cast<Bytef*>(inputBuffer.asMutablePointer());
                zlibStream.avail_in = static_cast<uInt>(got);
            }

            int result = inflate(&zlibStream, Z_NO_FLUSH);

            if (result == Z_STREAM_END || result == Z_NEED_DICT)
            {
                finished = true;
                break;
            }

            if (result == Z_BUF_ERROR)
            {
                // Try to provide more input by compacting remaining bytes and refilling
                if (zlibStream.avail_in > 0)
                {
                    // Move remaining input to start
                    std::memmove(inputBuffer.asMutablePointer(), zlibStream.next_in, zlibStream.avail_in);
                }

                // Read more after remaining
                usize const remain = static_cast<usize>(zlibStream.avail_in);
                usize const toFill = inputBuffer.getCount() - remain;
                usize const remaining = (compressedLength > 0) ? static_cast<usize>(std::max<int64>(0, compressedLength - compressedRead)) : toFill;
                usize const request = std::min(toFill, remaining);
                usize const got = request > 0 ? baseStream->read(inputBuffer.asMutablePointer() + remain, request) : 0;

                if (got == 0 && remain == 0)
                {
                    finished = true;
                    break;
                }

                compressedRead += static_cast<int64>(got);
                zlibStream.next_in = reinterpret_cast<Bytef*>(inputBuffer.asMutablePointer());
                zlibStream.avail_in = static_cast<uInt>(remain + got);
                continue;
            }

            if (result != Z_OK)
            {
                finished = true;
                break;
            }
        }

        usize const byteCount = static_cast<usize>(size - zlibStream.avail_out);
        position += static_cast<int64>(byteCount);
        return byteCount;
    }

    int64 DeflateDecompressStream::getLength() const
    {
        if (knownUncompressedLength >= 0)
        {
            return knownUncompressedLength;
        }

        return -1;
    }

    DeflateDecompressStream::~DeflateDecompressStream()
    {
        if (initialized)
        {
            inflateEnd(&zlibStream);
        }
    }
}
