#pragma once

#include "Mosaic/Data/AudioEncoder.hpp"

namespace Mosaic::Wav
{
    class WavEncoder final : public AudioEncoder
    {
    public:
        ErrorResult<Data::EncoderError> encode() override;

    private:
        bool writeHeader(Stream& stream, Data::Audio const& audio, uint16 audioFormat, uint16 bitsPerSample);
        bool convertFloatToRaw(Vector<float> const& samples, Vector<uint8>& out, int32 bitsPerSample, int64 frameCount, int32 channelCount);
    };
}

