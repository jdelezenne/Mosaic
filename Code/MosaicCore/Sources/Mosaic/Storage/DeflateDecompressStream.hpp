#pragma once

#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Storage/Stream.hpp"

#include <zlib.h>

namespace Mosaic
{
    class DeflateDecompressStream final : public Stream
    {
    private:
        SharedPtr<Stream> baseStream;
        int64 compressedOffset = 0;
        int64 compressedLength = 0;
        bool rawDeflate = true;
        int64 knownUncompressedLength = -1;

        mutable int64 position = 0;
        mutable int64 compressedRead = 0;
        mutable bool finished = false;
        mutable bool initialized = false;

        mutable Vector<uint8> inputBuffer;
        mutable z_stream zlibStream;

    public:
        DeflateDecompressStream(SharedPtr<Stream> base, int64 offset, int64 length, bool raw, Optional<int64> knownUncomp = Optional<int64>{});

        ~DeflateDecompressStream() override;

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
            return false;
        }

        usize read(void* buffer, usize size) override;

        usize write(void const*, usize) override
        {
            return 0;
        }

        bool seek(int64, StreamSeekOrigin) override
        {
            return false;
        }

        int64 getPosition() const override
        {
            return position;
        }

        int64 getLength() const override;

        void flush() override
        {
        }
    };
}
