#pragma once

#include "Mosaic/Builtins/Data/Audio.hpp"
#include "Mosaic/Data/AudioDecoder.hpp"
#include "Mosaic/Data/Encoder.hpp"

#include <variant>

namespace Mosaic::Data
{
    enum class AudioEncodingFormat
    {
        Pcm,
        IeeeFloat,
        Mulaw,
        Alaw,
        MsAdpcm,
    };

    struct AudioEncodingOptions final
    {
        AudioEncodingFormat format = AudioEncodingFormat::Pcm;
        int32 bitsPerSample = 16;
        int32 sampleRate = 0;
        int32 channelCount = 0;
        bool normalizeVolume = false;
    };
}

namespace Mosaic
{
    class AudioEncoder : public Data::Encoder
    {
    protected:
        Data::AudioEncodingOptions audioOptions;

    public:
        virtual ~AudioEncoder() = default;

        ErrorResult<Data::EncoderError> initialize(Data::EncodingContext const& context) override
        {
            auto result = Data::Encoder::initialize(context);
            if (result.isError())
            {
                return result;
            }

            auto const& options = context.options;
            if (auto it = options.find("format"); it != options.end())
            {
                auto const& formatValue = it->second;
                if (std::holds_alternative<String>(formatValue))
                {
                    String const& format = std::get<String>(formatValue);
                    if (format == "pcm")
                    {
                        audioOptions.format = Data::AudioEncodingFormat::Pcm;
                    }
                    else if (format == "float")
                    {
                        audioOptions.format = Data::AudioEncodingFormat::IeeeFloat;
                    }
                    else if (format == "mulaw")
                    {
                        audioOptions.format = Data::AudioEncodingFormat::Mulaw;
                    }
                    else if (format == "alaw")
                    {
                        audioOptions.format = Data::AudioEncodingFormat::Alaw;
                    }
                }
            }

            if (auto it = options.find("bitsPerSample"); it != options.end())
            {
                auto const& bitsValue = it->second;
                if (std::holds_alternative<int64>(bitsValue))
                {
                    audioOptions.bitsPerSample = static_cast<int32>(std::get<int64>(bitsValue));
                }
            }

            if (auto it = options.find("sampleRate"); it != options.end())
            {
                auto const& rateValue = it->second;
                if (std::holds_alternative<int64>(rateValue))
                {
                    audioOptions.sampleRate = static_cast<int32>(std::get<int64>(rateValue));
                }
            }

            if (auto it = options.find("channelCount"); it != options.end())
            {
                auto const& channelsValue = it->second;
                if (std::holds_alternative<int64>(channelsValue))
                {
                    audioOptions.channelCount = static_cast<int32>(std::get<int64>(channelsValue));
                }
            }

            if (auto it = options.find("normalizeVolume"); it != options.end())
            {
                auto const& normalizeValue = it->second;
                if (std::holds_alternative<bool>(normalizeValue))
                {
                    audioOptions.normalizeVolume = std::get<bool>(normalizeValue);
                }
            }

            return makeSuccess<Data::EncoderError>();
        }

    protected:
        AudioDecoder* getAudioDecoder()
        {
            return dynamic_cast<AudioDecoder*>(getEncodingContext().decoder);
        }

        AudioDecoder const* getAudioDecoder() const
        {
            return dynamic_cast<AudioDecoder const*>(getEncodingContext().decoder);
        }

        Data::Audio const* getAudio() const
        {
            auto const* audioDecoder = getAudioDecoder();
            return audioDecoder != nullptr ? audioDecoder->getAudio() : nullptr;
        }
    };
}

