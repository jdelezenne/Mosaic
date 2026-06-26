#pragma once

#include "Mosaic/Core/Types.hpp"

#include <cstring>

namespace Mosaic
{
    enum class Endianness
    {
        Little,
        Big,
    };

#if defined(__BYTE_ORDER__) && defined(__ORDER_LITTLE_ENDIAN__) && defined(__ORDER_BIG_ENDIAN__)
    constexpr Endianness systemEndianness = (__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__) ? Endianness::Little : Endianness::Big;
#else
    namespace { constexpr uint32 endiannessTest = 0x01020304; }
    constexpr Endianness systemEndianness = (static_cast<uint8 const&>(endiannessTest) == 0x04) ? Endianness::Little : Endianness::Big;
#endif
}

namespace Mosaic::ByteOrder
{
#pragma region Little Endian

    inline uint16 readU16LE(uint8 const* p)
    {
        return static_cast<uint16>(p[0] | (static_cast<uint16>(p[1]) << 8));
    }

    inline void writeU16LE(uint8* p, uint16 value)
    {
        p[0] = static_cast<uint8>(value & 0xFF);
        p[1] = static_cast<uint8>((value >> 8) & 0xFF);
    }

    inline uint32 readU32LE(uint8 const* p)
    {
        return static_cast<uint32>(p[0] |
                                   (static_cast<uint32>(p[1]) << 8) |
                                   (static_cast<uint32>(p[2]) << 16) |
                                   (static_cast<uint32>(p[3]) << 24));
    }

    inline void writeU32LE(uint8* p, uint32 value)
    {
        p[0] = static_cast<uint8>(value & 0xFF);
        p[1] = static_cast<uint8>((value >> 8) & 0xFF);
        p[2] = static_cast<uint8>((value >> 16) & 0xFF);
        p[3] = static_cast<uint8>((value >> 24) & 0xFF);
    }

    inline uint64 readU64LE(uint8 const* p)
    {
        return static_cast<uint64>(p[0]) |
               (static_cast<uint64>(p[1]) << 8) |
               (static_cast<uint64>(p[2]) << 16) |
               (static_cast<uint64>(p[3]) << 24) |
               (static_cast<uint64>(p[4]) << 32) |
               (static_cast<uint64>(p[5]) << 40) |
               (static_cast<uint64>(p[6]) << 48) |
               (static_cast<uint64>(p[7]) << 56);
    }

    inline void writeU64LE(uint8* p, uint64 value)
    {
        p[0] = static_cast<uint8>(value & 0xFF);
        p[1] = static_cast<uint8>((value >> 8) & 0xFF);
        p[2] = static_cast<uint8>((value >> 16) & 0xFF);
        p[3] = static_cast<uint8>((value >> 24) & 0xFF);
        p[4] = static_cast<uint8>((value >> 32) & 0xFF);
        p[5] = static_cast<uint8>((value >> 40) & 0xFF);
        p[6] = static_cast<uint8>((value >> 48) & 0xFF);
        p[7] = static_cast<uint8>((value >> 56) & 0xFF);
    }

    inline float readFloatLE(uint8 const* p)
    {
        uint32 const bits = readU32LE(p);
        float value;
        std::memcpy(&value, &bits, sizeof(value));
        return value;
    }

    inline void writeFloatLE(uint8* p, float value)
    {
        uint32 bits;
        std::memcpy(&bits, &value, sizeof(bits));
        writeU32LE(p, bits);
    }

    inline double readDoubleLE(uint8 const* p)
    {
        uint64 const bits = readU64LE(p);
        double value;
        std::memcpy(&value, &bits, sizeof(value));
        return value;
    }

    inline void writeDoubleLE(uint8* p, double value)
    {
        uint64 bits;
        std::memcpy(&bits, &value, sizeof(bits));
        writeU64LE(p, bits);
    }

#pragma endregion

#pragma region Big Endian

    inline uint16 readU16BE(uint8 const* p)
    {
        return static_cast<uint16>((static_cast<uint16>(p[0]) << 8) | static_cast<uint16>(p[1]));
    }

    inline void writeU16BE(uint8* p, uint16 value)
    {
        p[0] = static_cast<uint8>((value >> 8) & 0xFF);
        p[1] = static_cast<uint8>(value & 0xFF);
    }

    inline uint32 readU32BE(uint8 const* p)
    {
        return (static_cast<uint32>(p[0]) << 24) |
               (static_cast<uint32>(p[1]) << 16) |
               (static_cast<uint32>(p[2]) << 8) |
               static_cast<uint32>(p[3]);
    }

    inline void writeU32BE(uint8* p, uint32 value)
    {
        p[0] = static_cast<uint8>((value >> 24) & 0xFF);
        p[1] = static_cast<uint8>((value >> 16) & 0xFF);
        p[2] = static_cast<uint8>((value >> 8) & 0xFF);
        p[3] = static_cast<uint8>(value & 0xFF);
    }

    inline uint64 readU64BE(uint8 const* p)
    {
        return (static_cast<uint64>(p[0]) << 56) |
               (static_cast<uint64>(p[1]) << 48) |
               (static_cast<uint64>(p[2]) << 40) |
               (static_cast<uint64>(p[3]) << 32) |
               (static_cast<uint64>(p[4]) << 24) |
               (static_cast<uint64>(p[5]) << 16) |
               (static_cast<uint64>(p[6]) << 8) |
               static_cast<uint64>(p[7]);
    }

    inline void writeU64BE(uint8* p, uint64 value)
    {
        p[0] = static_cast<uint8>((value >> 56) & 0xFF);
        p[1] = static_cast<uint8>((value >> 48) & 0xFF);
        p[2] = static_cast<uint8>((value >> 40) & 0xFF);
        p[3] = static_cast<uint8>((value >> 32) & 0xFF);
        p[4] = static_cast<uint8>((value >> 24) & 0xFF);
        p[5] = static_cast<uint8>((value >> 16) & 0xFF);
        p[6] = static_cast<uint8>((value >> 8) & 0xFF);
        p[7] = static_cast<uint8>(value & 0xFF);
    }

    inline float readFloatBE(uint8 const* p)
    {
        uint32 const bits = readU32BE(p);
        float value;
        std::memcpy(&value, &bits, sizeof(value));
        return value;
    }

    inline void writeFloatBE(uint8* p, float value)
    {
        uint32 bits;
        std::memcpy(&bits, &value, sizeof(bits));
        writeU32BE(p, bits);
    }

    inline double readDoubleBE(uint8 const* p)
    {
        uint64 const bits = readU64BE(p);
        double value;
        std::memcpy(&value, &bits, sizeof(value));
        return value;
    }

    inline void writeDoubleBE(uint8* p, double value)
    {
        uint64 bits;
        std::memcpy(&bits, &value, sizeof(bits));
        writeU64BE(p, bits);
    }

#pragma endregion
}
