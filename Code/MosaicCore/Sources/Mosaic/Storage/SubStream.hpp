#pragma once

#include "Mosaic/Core/MathUtilities.hpp"
#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Storage/Stream.hpp"

namespace Mosaic
{
    class SubStream final : public Stream
    {
    private:
        SharedPtr<Stream> baseStream;
        int64 baseOffset = 0;
        int64 subLength = 0;
        int64 position = 0;

    public:
        SubStream(SharedPtr<Stream> base, int64 offset, int64 length)
            : baseStream(std::move(base))
            , baseOffset(offset)
            , subLength(length)
            , position(0)
        {
        }

        bool canRead() const override
        {
            return baseStream && baseStream->canRead();
        }

        bool canWrite() const override
        {
            return false;
        }

        bool canSeek() const override
        {
            return (baseStream != nullptr) && baseStream->canSeek();
        }

        usize read(void* buffer, usize size) override
        {
            if (baseStream == nullptr)
            {
                return 0;
            }

            if (position >= subLength)
            {
                return 0;
            }

            int64 remaining = subLength - position;
            usize toRead = static_cast<usize>(std::min<int64>(static_cast<int64>(size), remaining));

            baseStream->seek(baseOffset + position, StreamSeekOrigin::Begin);

            usize readBytes = baseStream->read(buffer, toRead);
            position += static_cast<int64>(readBytes);
            return readBytes;
        }

        usize write(void const*, usize) override
        {
            return 0;
        }

        bool seek(int64 offset, StreamSeekOrigin origin) override
        {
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
                    newPos = subLength + offset;
                    break;
            }

            MathUtilities::clamp(newPos, 0, subLength);
            position = newPos;
            return true;
        }

        int64 getPosition() const override
        {
            return position;
        }

        int64 getLength() const override
        {
            return subLength;
        }

        void flush() override
        {
        }
    };
}
