#pragma once

#include "Mosaic/Storage/Stream.hpp"

namespace Mosaic
{
    class StreamReader final
    {
    private:
        Stream& stream;

    public:
        explicit StreamReader(Stream& stream)
            : stream(stream)
        {
        }

        bool seek(int64 offset, StreamSeekOrigin origin)
        {
            return stream.seek(offset, origin);
        }

        int64 getPosition() const
        {
            return stream.getPosition();
        }

        int64 getLength() const
        {
            return stream.getLength();
        }

        bool readBytes(void* buffer, usize size)
        {
            return stream.read(buffer, size) == size;
        }

        bool writeBytes(void const* buffer, usize size)
        {
            return stream.write(buffer, size) == size;
        }

        bool readUInt8(uint8& out)
        {
            return readBytes(&out, sizeof(out));
        }

        bool readInt8(int8& out)
        {
            return readBytes(&out, sizeof(out));
        }

        bool readUInt16(uint16& out)
        {
            return readBytes(&out, sizeof(out));
        }

        bool readInt16(int16& out)
        {
            return readBytes(&out, sizeof(out));
        }

        bool readUInt32(uint32& out)
        {
            return readBytes(&out, sizeof(out));
        }

        bool readInt32(int32& out)
        {
            return readBytes(&out, sizeof(out));
        }

        bool readUInt64(uint64& out)
        {
            return readBytes(&out, sizeof(out));
        }

        bool readInt64(int64& out)
        {
            return readBytes(&out, sizeof(out));
        }
    };
}
