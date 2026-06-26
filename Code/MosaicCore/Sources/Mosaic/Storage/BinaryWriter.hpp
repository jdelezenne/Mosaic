#pragma once

#include "Mosaic/Core/ByteOrder.hpp"
#include "Mosaic/Storage/Stream.hpp"

#include <cstring>

namespace Mosaic
{
    class BinaryWriter final
    {
    private:
        Stream& stream;
        Endianness byteOrder;

    public:
        BinaryWriter(Stream& stream, Endianness order)
            : stream(stream)
            , byteOrder(order)
        {
        }

        static BinaryWriter littleEndian(Stream& stream)
        {
            return BinaryWriter(stream, Endianness::Little);
        }

        static BinaryWriter bigEndian(Stream& stream)
        {
            return BinaryWriter(stream, Endianness::Big);
        }

        Endianness getByteOrder() const
        {
            return byteOrder;
        }

        void setByteOrder(Endianness order)
        {
            byteOrder = order;
        }

        bool writeBytes(void const* buffer, usize size)
        {
            return stream.write(buffer, size) == size;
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
            uint8 buffer[2];
            if (byteOrder == Endianness::Little)
            {
                ByteOrder::writeU16LE(buffer, value);
            }
            else
            {
                ByteOrder::writeU16BE(buffer, value);
            }

            return writeBytes(buffer, sizeof(buffer));
        }

        bool writeInt16(int16 value)
        {
            return writeUInt16(static_cast<uint16>(value));
        }

        bool writeUInt32(uint32 value)
        {
            uint8 buffer[4];
            if (byteOrder == Endianness::Little)
            {
                ByteOrder::writeU32LE(buffer, value);
            }
            else
            {
                ByteOrder::writeU32BE(buffer, value);
            }

            return writeBytes(buffer, sizeof(buffer));
        }

        bool writeInt32(int32 value)
        {
            return writeUInt32(static_cast<uint32>(value));
        }

        bool writeUInt64(uint64 value)
        {
            uint8 buffer[8];
            if (byteOrder == Endianness::Little)
            {
                buffer[0] = static_cast<uint8>(value & 0xFF);
                buffer[1] = static_cast<uint8>((value >> 8) & 0xFF);
                buffer[2] = static_cast<uint8>((value >> 16) & 0xFF);
                buffer[3] = static_cast<uint8>((value >> 24) & 0xFF);
                buffer[4] = static_cast<uint8>((value >> 32) & 0xFF);
                buffer[5] = static_cast<uint8>((value >> 40) & 0xFF);
                buffer[6] = static_cast<uint8>((value >> 48) & 0xFF);
                buffer[7] = static_cast<uint8>((value >> 56) & 0xFF);
            }
            else
            {
                buffer[0] = static_cast<uint8>((value >> 56) & 0xFF);
                buffer[1] = static_cast<uint8>((value >> 48) & 0xFF);
                buffer[2] = static_cast<uint8>((value >> 40) & 0xFF);
                buffer[3] = static_cast<uint8>((value >> 32) & 0xFF);
                buffer[4] = static_cast<uint8>((value >> 24) & 0xFF);
                buffer[5] = static_cast<uint8>((value >> 16) & 0xFF);
                buffer[6] = static_cast<uint8>((value >> 8) & 0xFF);
                buffer[7] = static_cast<uint8>(value & 0xFF);
            }

            return writeBytes(buffer, sizeof(buffer));
        }

        bool writeInt64(int64 value)
        {
            return writeUInt64(static_cast<uint64>(value));
        }

        bool writeFloat(float value)
        {
            uint8 buffer[4];
            if (byteOrder == Endianness::Little)
            {
                ByteOrder::writeFloatLE(buffer, value);
            }
            else
            {
                ByteOrder::writeFloatBE(buffer, value);
            }

            return writeBytes(buffer, sizeof(buffer));
        }

        bool writeDouble(double value)
        {
            uint64 bits;
            std::memcpy(&bits, &value, sizeof(bits));
            return writeUInt64(bits);
        }
    };
}

