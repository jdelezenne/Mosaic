#pragma once

#include "Mosaic/Storage/Stream.hpp"

namespace Mosaic
{
    class StreamWriter final
    {
    private:
        Stream& stream;

    public:
        explicit StreamWriter(Stream& stream)
            : stream(stream)
        {
        }

        usize write(void const* buffer, usize size)
        {
            return stream.write(buffer, size);
        }

        bool writeBytes(void const* buffer, usize size)
        {
            return stream.write(buffer, size) == size;
        }

        bool readBytes(void* buffer, usize size)
        {
            return stream.read(buffer, size) == size;
        }

        bool writeUInt8(uint8 value)
        {
            return writeBytes(&value, sizeof(value));
        }

        bool writeInt8(int8 value)
        {
            return writeBytes(&value, sizeof(value));
        }

        bool writeUInt16(uint16 value)
        {
            return writeBytes(&value, sizeof(value));
        }

        bool writeInt16(int16 value)
        {
            return writeBytes(&value, sizeof(value));
        }

        bool writeUInt32(uint32 value)
        {
            return writeBytes(&value, sizeof(value));
        }

        bool writeInt32(int32 value)
        {
            return writeBytes(&value, sizeof(value));
        }

        bool writeUInt64(uint64 value)
        {
            return writeBytes(&value, sizeof(value));
        }

        bool writeInt64(int64 value)
        {
            return writeBytes(&value, sizeof(value));
        }

        usize write(Vector<uint8> const& bytes)
        {
            if (bytes.getCount() == 0)
            {
                return 0;
            }

            return write(bytes.asPointer(), static_cast<usize>(bytes.getCount()));
        }

        bool write(StringView text)
        {
            if (text.isEmpty())
            {
                return true;
            }

            return writeBytes(text.asPointer(), static_cast<usize>(text.getCount()));
        }

        bool writeLine(StringView text)
        {
            if (text.isEmpty())
            {
                return true;
            }

            return writeBytes(text.asPointer(), static_cast<usize>(text.getCount())) && writeBytes("\n", 1);
        }
    };
}
