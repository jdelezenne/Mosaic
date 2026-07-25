#pragma once

#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Storage/Stream.hpp"

#include <cstring>

namespace Mosaic
{
    class MemoryStream final : public Stream
    {
    private:
        Vector<uint8> buffer;
        int64 position = 0;

    public:
        explicit MemoryStream(Vector<uint8> data)
            : buffer(std::move(data))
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

        usize read(void* outBuffer, usize size) override
        {
            if (position >= static_cast<int64>(buffer.getCount()))
            {
                return 0;
            }

            usize remaining = static_cast<usize>(buffer.getCount() - static_cast<usize>(position));
            size = std::min(size, remaining);

            std::memcpy(outBuffer, buffer.asPointer() + position, size);

            position += static_cast<int64>(size);
            return size;
        }

        usize write(void const*, usize) override
        {
            return 0;
        }

        bool seek(int64 offset, StreamSeekOrigin origin) override
        {
            int64 base = 0;
            switch (origin)
            {
                case StreamSeekOrigin::Begin:
                    base = 0;
                    break;

                case StreamSeekOrigin::Current:
                    base = position;
                    break;

                case StreamSeekOrigin::End:
                    base = static_cast<int64>(buffer.getCount());
                    break;
            }

            int64 next = base + offset;
            if (next < 0)
            {
                next = 0;
            }

            if (next > static_cast<int64>(buffer.getCount()))
            {
                next = static_cast<int64>(buffer.getCount());
            }

            position = next;
            return true;
        }

        int64 getPosition() const override
        {
            return position;
        }

        int64 getLength() const override
        {
            return static_cast<int64>(buffer.getCount());
        }

        void flush() override
        {
        }
    };
}
