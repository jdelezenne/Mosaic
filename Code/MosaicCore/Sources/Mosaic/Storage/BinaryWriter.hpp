#pragma once

#include "Ark/Collections/ByteOrder.hpp"
#include "Mosaic/Storage/Stream.hpp"

#include <cstring>

namespace Mosaic
{
    class BinaryWriter final
    {
    private:
        Stream& stream;
        Ark::ByteOrder byteOrder;

    public:
        BinaryWriter(Stream& stream, Ark::ByteOrder order)
            : stream(stream)
            , byteOrder(order)
        {
        }

        static BinaryWriter littleEndian(Stream& stream)
        {
            return BinaryWriter(stream, Ark::ByteOrder::LittleEndian);
        }

        static BinaryWriter bigEndian(Stream& stream)
        {
            return BinaryWriter(stream, Ark::ByteOrder::BigEndian);
        }

        Ark::ByteOrder getByteOrder() const
        {
            return byteOrder;
        }

        void setByteOrder(Ark::ByteOrder order)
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
            if (byteOrder == Ark::ByteOrder::LittleEndian)
            {
                Ark::ByteSwap::storeUInt16LE(buffer, value);
            }
            else
            {
                Ark::ByteSwap::storeUInt16BE(buffer, value);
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
            if (byteOrder == Ark::ByteOrder::LittleEndian)
            {
                Ark::ByteSwap::storeUInt32LE(buffer, value);
            }
            else
            {
                Ark::ByteSwap::storeUInt32BE(buffer, value);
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
            if (byteOrder == Ark::ByteOrder::LittleEndian)
            {
                Ark::ByteSwap::storeUInt64LE(buffer, value);
            }
            else
            {
                Ark::ByteSwap::storeUInt64BE(buffer, value);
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
            if (byteOrder == Ark::ByteOrder::LittleEndian)
            {
                Ark::ByteSwap::storeFloatLE(buffer, value);
            }
            else
            {
                Ark::ByteSwap::storeFloatBE(buffer, value);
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
