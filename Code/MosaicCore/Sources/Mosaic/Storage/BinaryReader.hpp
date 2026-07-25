#pragma once

#include "Ark/Collections/ByteOrder.hpp"
#include "Mosaic/Storage/Stream.hpp"

#include <cstring>

namespace Mosaic
{
    class BinaryReader final
    {
    private:
        Stream& stream;
        Ark::ByteOrder byteOrder;

    public:
        BinaryReader(Stream& stream, Ark::ByteOrder order)
            : stream(stream)
            , byteOrder(order)
        {
        }

        static BinaryReader littleEndian(Stream& stream)
        {
            return BinaryReader(stream, Ark::ByteOrder::LittleEndian);
        }

        static BinaryReader bigEndian(Stream& stream)
        {
            return BinaryReader(stream, Ark::ByteOrder::BigEndian);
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

        Ark::ByteOrder getByteOrder() const
        {
            return byteOrder;
        }

        void setByteOrder(Ark::ByteOrder order)
        {
            byteOrder = order;
        }

        bool readBytes(void* buffer, usize size)
        {
            return stream.read(buffer, size) == size;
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
            uint8 buffer[2];
            if (!readBytes(buffer, sizeof(buffer)))
            {
                return false;
            }

            out = (byteOrder == Ark::ByteOrder::LittleEndian)
                ? Ark::ByteSwap::loadUInt16LE(buffer)
                : Ark::ByteSwap::loadUInt16BE(buffer);
            return true;
        }

        bool readInt16(int16& out)
        {
            uint16 value;
            if (!readUInt16(value))
            {
                return false;
            }

            out = static_cast<int16>(value);
            return true;
        }

        bool readUInt32(uint32& out)
        {
            uint8 buffer[4];
            if (!readBytes(buffer, sizeof(buffer)))
            {
                return false;
            }

            out = (byteOrder == Ark::ByteOrder::LittleEndian)
                ? Ark::ByteSwap::loadUInt32LE(buffer)
                : Ark::ByteSwap::loadUInt32BE(buffer);
            return true;
        }

        bool readInt32(int32& out)
        {
            uint32 value;
            if (!readUInt32(value))
            {
                return false;
            }

            out = static_cast<int32>(value);
            return true;
        }

        bool readUInt64(uint64& out)
        {
            uint8 buffer[8];
            if (!readBytes(buffer, sizeof(buffer)))
            {
                return false;
            }

            out = (byteOrder == Ark::ByteOrder::LittleEndian)
                ? Ark::ByteSwap::loadUInt64LE(buffer)
                : Ark::ByteSwap::loadUInt64BE(buffer);
            return true;
        }

        bool readInt64(int64& out)
        {
            uint64 value;
            if (!readUInt64(value))
            {
                return false;
            }

            out = static_cast<int64>(value);
            return true;
        }

        bool readFloat(float& out)
        {
            uint8 buffer[4];
            if (!readBytes(buffer, sizeof(buffer)))
            {
                return false;
            }

            out = (byteOrder == Ark::ByteOrder::LittleEndian)
                ? Ark::ByteSwap::loadFloatLE(buffer)
                : Ark::ByteSwap::loadFloatBE(buffer);
            return true;
        }

        bool readDouble(double& out)
        {
            uint64 bits;
            if (!readUInt64(bits))
            {
                return false;
            }

            std::memcpy(&out, &bits, sizeof(out));
            return true;
        }
    };
}
