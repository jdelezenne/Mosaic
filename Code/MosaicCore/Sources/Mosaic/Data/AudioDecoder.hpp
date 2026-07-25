#pragma once

#include "Mosaic/Builtins/Data/Audio.hpp"
#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Data/Decoder.hpp"

namespace Mosaic::Data
{
    struct AudioBuffer final
    {
        Vector<float> samples;
        int32 sampleRate = 0;
        int32 channelCount = 0;
        int64 startFrame = 0;
        int64 frameCount = 0;
        
        bool isEmpty() const
        {
            return samples.isEmpty();
        }
    };

    struct RawAudioBuffer final
    {
        Vector<uint8> data;
        int32 sampleRate = 0;
        int32 channelCount = 0;
        int32 bitsPerSample = 0;
        int64 startFrame = 0;
        int64 frameCount = 0;
        
        bool isEmpty() const
        {
            return data.isEmpty();
        }
    };

    enum class AudioDecoderCapability
    {
        MetadataOnly = 1 << 0,
        FullDecode = 1 << 1,
        StreamingDecode = 1 << 2,
        SeekableStreaming = 1 << 3,
    };
}

namespace Mosaic
{
    class AudioDecoder : public Data::Decoder
    {
    public:
        virtual ~AudioDecoder() = default;

        TypeId getTypeId() const override
        {
            return MOSAIC_TYPE_ID(Data::Audio);
        }

        void const* getData() const override
        {
            return getAudio();
        }

        virtual Data::Audio const* getAudio() const = 0;

        virtual Result<Data::RawAudioBuffer, Data::DecoderError> getRawFrames(int64 startFrame, int64 frameCount) = 0;
        virtual Result<Data::AudioBuffer, Data::DecoderError> decodeFrames(int64 startFrame, int64 frameCount) = 0;
    };
}
