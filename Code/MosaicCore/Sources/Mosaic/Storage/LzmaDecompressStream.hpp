#pragma once

#include "Mosaic/Compression/Lzma.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Storage/Stream.hpp"

#include <memory>

namespace Mosaic
{
    class LzmaDecompressStream final : public Stream
    {
    private:
        std::shared_ptr<Stream> baseStream;
        int64 compressedOffset = 0;
        int64 compressedLength = 0;

        mutable Vector<uint8> decompressed;
        mutable bool isDecoded = false;
        mutable int64 position = 0;

        bool ensureDecoded() const
        {
            if (isDecoded)
            {
                return true;
            }

            if (baseStream == nullptr || compressedLength <= 0)
            {
                return false;
            }
            Vector<uint8> compressed;
            compressed.resize(static_cast<usize>(compressedLength));
            baseStream->seek(compressedOffset, StreamSeekOrigin::Begin);
            if (baseStream->read(compressed.asMutablePointer(), compressed.getCount()) != compressed.getCount())
            {
                return false;
            }
            usize outCapacity = compressed.getCount() * 8 + 65536;
            if (outCapacity < 1024)
            {
                outCapacity = 1024;
            }
            decompressed.resize(outCapacity);
            usize actual = 0;
            Compression::LzmaParams params{
                .input = compressed.asPointer(),
                .inputSize = compressed.getCount(),
                .output = decompressed.asMutablePointer(),
                .outputCapacity = decompressed.getCount(),
                .outputSize = &actual,
                .hasHeader = true,
            };
            if (!Compression::lzmaDecompress(params))
            {
                return false;
            }
            decompressed.resize(actual);
            isDecoded = true;
            position = 0;
            return true;
        }

    public:
        LzmaDecompressStream(std::shared_ptr<Stream> base, int64 offset, int64 length)
            : baseStream(std::move(base))
            , compressedOffset(offset)
            , compressedLength(length)
        {
        }

        bool canRead() const override
        {
            return true;
        }
        bool canWrite() const override
        {
            return false;
        }
        bool canSeek() const override
        {
            return true;
        }

        usize read(void* buffer, usize size) override
        {
            if (!ensureDecoded())
            {
                return 0;
            }
            int64 remaining = static_cast<int64>(decompressed.getCount()) - position;
            if (remaining <= 0)
            {
                return 0;
            }
            usize toRead = static_cast<usize>(std::min<int64>(remaining, static_cast<int64>(size)));
            std::memcpy(buffer, decompressed.asPointer() + position, toRead);
            position += static_cast<int64>(toRead);
            return toRead;
        }

        usize write(void const*, usize) override
        {
            return 0;
        }

        bool seek(int64 offset, StreamSeekOrigin origin) override
        {
            if (!ensureDecoded())
            {
                return false;
            }
            int64 newPos = position;
            switch (origin)
            {
                case StreamSeekOrigin::Begin:
                    newPos = offset;
                    break;
                case StreamSeekOrigin::Current:
                    newPos = position + offset;
                    break;
                case StreamSeekOrigin::End:
                    newPos = static_cast<int64>(decompressed.getCount()) + offset;
                    break;
            }
            newPos = std::clamp<int64>(newPos, 0, static_cast<int64>(decompressed.getCount()));
            position = newPos;
            return true;
        }

        int64 getPosition() const override
        {
            return position;
        }
        int64 getLength() const override
        {
            return ensureDecoded() ? static_cast<int64>(decompressed.getCount()) : 0;
        }
        void flush() override
        {
        }
    };
}
