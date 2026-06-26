#pragma once

#include "Mosaic/Core/ByteOrder.hpp"
#include "Mosaic/Storage/Stream.hpp"

namespace Mosaic
{
    class BinaryReader final
    {
    private:
        Stream& stream;
        Endianness byteOrder;

    public:
        BinaryReader(Stream& stream, Endianness order)
            : stream(stream)
            , byteOrder(order)
        {
        }

        static BinaryReader littleEndian(Stream& stream)
        {
            return BinaryReader(stream, Endianness::Little);
        }

        static BinaryReader bigEndian(Stream& stream)
        {
            return BinaryReader(stream, Endianness::Big);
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

        Endianness getByteOrder() const
        {
            return byteOrder;
        }

        void setByteOrder(Endianness order)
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

            out = (byteOrder == Endianness::Little) 
                ? ByteOrder::readU16LE(buffer)
                : ByteOrder::readU16BE(buffer);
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

            out = (byteOrder == Endianness::Little)
                ? ByteOrder::readU32LE(buffer)
                : ByteOrder::readU32BE(buffer);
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

            if (byteOrder == Endianness::Little)
            {
                out = static_cast<uint64>(buffer[0]) |
                      (static_cast<uint64>(buffer[1]) << 8) |
                      (static_cast<uint64>(buffer[2]) << 16) |
                      (static_cast<uint64>(buffer[3]) << 24) |
                      (static_cast<uint64>(buffer[4]) << 32) |
                      (static_cast<uint64>(buffer[5]) << 40) |
                      (static_cast<uint64>(buffer[6]) << 48) |
                      (static_cast<uint64>(buffer[7]) << 56);
            }
            else
            {
                out = (static_cast<uint64>(buffer[0]) << 56) |
                      (static_cast<uint64>(buffer[1]) << 48) |
                      (static_cast<uint64>(buffer[2]) << 40) |
                      (static_cast<uint64>(buffer[3]) << 32) |
                      (static_cast<uint64>(buffer[4]) << 24) |
                      (static_cast<uint64>(buffer[5]) << 16) |
                      (static_cast<uint64>(buffer[6]) << 8) |
                      static_cast<uint64>(buffer[7]);
            }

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

            out = (byteOrder == Endianness::Little)
                ? ByteOrder::readFloatLE(buffer)
                : ByteOrder::readFloatBE(buffer);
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

