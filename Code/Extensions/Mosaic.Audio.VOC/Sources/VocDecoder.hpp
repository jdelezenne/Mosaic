#pragma once

#include "Mosaic/Data/AudioDecoder.hpp"

namespace Mosaic::Voc
{
    class VocDecoder final : public AudioDecoder
    {
    public:
        ErrorResult<Data::DecoderError> decode() override;
        Data::Audio const* getAudio() const override;
        Result<Data::RawAudioBuffer, Data::DecoderError> getRawFrames(int64 startFrame, int64 frameCount) override;
        Result<Data::AudioBuffer, Data::DecoderError> decodeFrames(int64 startFrame, int64 frameCount) override;

    private:
        struct DataBlock
        {
            int64 offset;
            int64 size;
        };
        
        UniquePtr<Data::Audio> audio;
        Vector<DataBlock> dataBlocks;
        uint8 codec = 0;
        
        bool convertToFloat(Vector<uint8> const& raw, Vector<float>& out, uint8 codecType, int32 bitsPerSample);
    };
}

