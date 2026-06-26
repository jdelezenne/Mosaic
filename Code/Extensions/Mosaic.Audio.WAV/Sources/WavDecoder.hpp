#pragma once

#include "Riff.hpp"

#include "Mosaic/Data/AudioDecoder.hpp"

namespace Mosaic::Wav
{
    class WavDecoder final : public AudioDecoder
    {
    public:
        ErrorResult<Data::DecoderError> decode() override;
        Data::Audio const* getAudio() const override;
        Result<Data::RawAudioBuffer, Data::DecoderError> getRawFrames(int64 startFrame, int64 frameCount) override;
        Result<Data::AudioBuffer, Data::DecoderError> decodeFrames(int64 startFrame, int64 frameCount) override;

    private:
        UniquePtr<Data::Audio> audio;
        Riff::Chunk dataChunk = {};
        Vector<uint8> fmtData;
        uint16 audioFormat = 0;
        uint16 bitsPerSample = 0;
        uint16 blockAlign = 0;
        uint16 adpcmSamplesPerBlock = 0;
        Vector<int16> adpcmCoefficients;
        
        bool convertRawToFloat(Vector<uint8> const& raw, Vector<float>& out, int64 frameCount) const;
        void convertMulawToFloat(Vector<uint8> const& raw, Vector<float>& out) const;
        void convertAlawToFloat(Vector<uint8> const& raw, Vector<float>& out) const;
        void convertMsAdpcmToFloat(Vector<uint8> const& raw, Vector<float>& out) const;
    };
}
