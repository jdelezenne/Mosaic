#pragma once

#include "Mosaic/Core/Types.hpp"

namespace Mosaic::Wav
{
    // FourCCs
    enum class FourCc : uint32
    {
        Wave = ('W') | ('A' << 8) | ('V' << 16) | ('E' << 24),
        Fmt  = ('f') | ('m' << 8) | ('t' << 16) | (' ' << 24),
        Data = ('d') | ('a' << 8) | ('t' << 16) | ('a' << 24),
        Fact = ('f') | ('a' << 8) | ('c' << 16) | ('t' << 24),
    };

    // Format codes
    enum class AudioFormat : uint16
    {
        Pcm = 0x0001,
        MsAdpcm = 0x0002,
        IeeeFloat = 0x0003,
        Alaw = 0x0006,
        Mulaw = 0x0007,
        ImaAdpcm = 0x0011,
        Mpeg = 0x0050,
        MpegLayer3 = 0x0055,
        Extensible = 0xFFFE,
    };

#pragma pack(push, 1)
    struct WaveFormat
    {
        uint16 formatTag;
        uint16 numChannels;
        uint32 samplesPerSec;
        uint32 avgBytesPerSec;
        uint16 blockAlign;
    };

    struct PcmWaveFormat
    {
        WaveFormat wf;
        uint16 bitsPerSample;
    };

    struct WaveFormatEx
    {
        uint16 audioFormat;
        uint16 numChannels;
        uint32 sampleRate;
        uint32 byteRate;
        uint16 blockAlign;
        uint16 bitsPerSample;
    };

    struct WaveFormatExtensible
    {
        uint16 audioFormat;
        uint16 numChannels;
        uint32 sampleRate;
        uint32 byteRate;
        uint16 blockAlign;
        uint16 bitsPerSample;
        uint16 cbSize;
        uint16 validBitsPerSample;
        uint32 channelMask;
        uint8 subFormat[16];
    };

    struct MpegLayer3WaveFormat
    {
        WaveFormatEx wfx;
        uint16 id;
        uint32 flags;
        uint16 blockSize;
        uint16 framesPerBlock;
        uint16 codecDelay;
    };

    struct Mpeg1WaveFormat
    {
        WaveFormatEx wfx;
        uint16 headLayer;
        uint32 headBitrate;
        uint16 headMode;
        uint16 headModeExt;
        uint16 headEmphasis;
        uint16 headFlags;
        uint32 ptsLow;
        uint32 ptsHigh;
    };

    struct FactChunk
    {
        uint32 sampleCount;
    };

    struct AdpcmWaveFormat
    {
        WaveFormatEx wfx;
        uint16 samplesPerBlock;
        uint16 numCoef;
    };

    struct AdpcmCoefSet
    {
        int16 coef1;
        int16 coef2;
    };
#pragma pack(pop)

    static_assert(sizeof(WaveFormatEx) == 16);
    static_assert(sizeof(WaveFormatExtensible) == 40);

    inline constexpr uint8 subformatPcm[16]      = {0x01,0x00,0x00,0x00, 0x10,0x00, 0x80,0x00, 0x00,0xAA,0x00,0x38,0x9B,0x71,0x00,0x00};
    inline constexpr uint8 subformatIeeeFloat[16]= {0x03,0x00,0x00,0x00, 0x10,0x00, 0x80,0x00, 0x00,0xAA,0x00,0x38,0x9B,0x71,0x00,0x00};
}


