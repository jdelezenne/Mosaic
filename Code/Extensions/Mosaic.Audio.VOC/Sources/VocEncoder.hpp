#pragma once

#include "Mosaic/Data/AudioEncoder.hpp"

namespace Mosaic::Voc
{
    class VocEncoder final : public AudioEncoder
    {
    public:
        ErrorResult<Data::EncoderError> encode() override;

    private:
        bool writeHeader(Stream& stream);
        bool writeNewSoundDataBlock(Stream& stream, Data::Audio const& audio, int32 bitsPerSample, Vector<uint8> const& rawData);
        bool convertFloatToRaw(Vector<float> const& samples, Vector<uint8>& out, int32 bitsPerSample, int64 frameCount, int32 channelCount);
    };
}

