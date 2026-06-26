#pragma once

#include "Mosaic/Core/Types.hpp"

namespace Mosaic::Voc
{
    constexpr char const* MagicString = "Creative Voice File\x1A";
    constexpr usize MagicStringLength = 20;
    constexpr uint16 Version110 = 0x010A;
    constexpr uint16 Version114 = 0x010E;

#pragma pack(push, 1)
    struct VocHeader
    {
        char magic[20];
        uint16 dataOffset;
        uint16 version;
        uint16 versionCheck;
    };
#pragma pack(pop)

    enum class BlockType : uint8
    {
        Terminator = 0x00,
        SoundData = 0x01,
        SoundDataContinuation = 0x02,
        Silence = 0x03,
        Marker = 0x04,
        Text = 0x05,
        RepeatStart = 0x06,
        RepeatEnd = 0x07,
        Extended = 0x08,
        NewSoundData = 0x09,
    };

#pragma pack(push, 1)
    struct BlockHeader
    {
        uint8 type;
        uint8 size[3];
    };

    struct SoundDataBlock
    {
        uint8 frequencyDivisor;
        uint8 codec;
    };

    struct ExtendedBlock
    {
        uint16 timeConstant;
        uint8 packingMethod;
        uint8 mode;
    };

    struct NewSoundDataBlock
    {
        uint32 sampleRate;
        uint8 bitsPerSample;
        uint8 channels;
        uint16 codec;
        uint8 reserved[4];
    };
#pragma pack(pop)

    enum class Codec : uint8
    {
        Pcm8Unsigned = 0x00,
        Adpcm4Bit = 0x01,
        Adpcm2_6Bit = 0x02,
        Adpcm2Bit = 0x03,
        Pcm16Signed = 0x04,
        Alaw = 0x06,
        Mulaw = 0x07,
    };
    
    enum class Codec16 : uint16
    {
        Adpcm4BitPacked = 0x200,
    };

    inline uint32 readBlockSize(uint8 const* sizeBytes)
    {
        return static_cast<uint32>(sizeBytes[0]) |
               (static_cast<uint32>(sizeBytes[1]) << 8) |
               (static_cast<uint32>(sizeBytes[2]) << 16);
    }

    inline void writeBlockSize(uint8* sizeBytes, uint32 size)
    {
        sizeBytes[0] = static_cast<uint8>(size & 0xFF);
        sizeBytes[1] = static_cast<uint8>((size >> 8) & 0xFF);
        sizeBytes[2] = static_cast<uint8>((size >> 16) & 0xFF);
    }

    inline uint32 calculateSampleRate(uint8 frequencyDivisor, uint8 timeConstant)
    {
        if (frequencyDivisor != 0)
        {
            return 1000000 / (256 - frequencyDivisor);
        }
        if (timeConstant != 0)
        {
            return 256000000UL / (65536 - (static_cast<uint32>(timeConstant) << 8));
        }
        return 11025;
    }

    inline uint8 calculateFrequencyDivisor(uint32 sampleRate)
    {
        if (sampleRate == 0)
        {
            return 0;
        }
        return static_cast<uint8>(256 - (1000000 / sampleRate));
    }
}

