#include "WavEncoder.hpp"

#include "Ark/Collections/ByteOrder.hpp"
#include "Mosaic/Storage/Stream.hpp"

#include "Riff.hpp"
#include "WavStructures.hpp"

#include <algorithm>
#include <cstring>

namespace Mosaic::Wav
{
    ErrorResult<Data::EncoderError> WavEncoder::encode()
    {
        auto const& context = getEncodingContext();
        
        if (context.decoder == nullptr)
        {
            return Data::EncoderError::InvalidInput;
        }

        auto* audioDecoder = getAudioDecoder();
        if (audioDecoder == nullptr)
        {
            return Data::EncoderError::NotSupported;
        }

        auto const* audio = audioDecoder->getAudio();
        if (audio == nullptr || audio->frameCount <= 0)
        {
            return Data::EncoderError::InvalidInput;
        }

        if (context.stream == nullptr || !context.stream->canWrite())
        {
            return Data::EncoderError::IoError;
        }

        int32 targetBits = audioOptions.bitsPerSample > 0 ? audioOptions.bitsPerSample : audio->bitsPerSample;
        if (targetBits == 0)
        {
            targetBits = 16;
        }

        uint16 audioFormat = 1;
        if (audioOptions.format == Data::AudioEncodingFormat::IeeeFloat || 
            (audioOptions.format == Data::AudioEncodingFormat::Pcm && (targetBits == 32 || targetBits == 64)))
        {
            audioFormat = static_cast<uint16>(AudioFormat::IeeeFloat);
        }

        if (!writeHeader(*context.stream, *audio, audioFormat, static_cast<uint16>(targetBits)))
        {
            return Data::EncoderError::IoError;
        }

        auto framesResult = audioDecoder->decodeFrames(0, audio->frameCount);
        if (framesResult.isError())
        {
            return Data::EncoderError::InvalidInput;
        }

        auto const& floatSamples = framesResult.getValue().samples;
        Vector<uint8> rawData;
        if (!convertFloatToRaw(floatSamples, rawData, targetBits, audio->frameCount, audio->channelCount))
        {
            return Data::EncoderError::InvalidInput;
        }

        if (context.stream->write(rawData.asPointer(), rawData.getCount()) != rawData.getCount())
        {
            return Data::EncoderError::IoError;
        }

        return makeSuccess<Data::EncoderError>();
    }

    bool WavEncoder::writeHeader(Stream& stream, Data::Audio const& audio, uint16 audioFormat, uint16 bitsPerSample)
    {
        int32 const bytesPerSample = bitsPerSample / 8;
        int32 const blockAlign = audio.channelCount * bytesPerSample;
        int32 const byteRate = audio.sampleRate * blockAlign;
        uint32 const dataSize = static_cast<uint32>(audio.frameCount * blockAlign);

        uint8 riffHeader[12];
        Ark::Collections::Slice<uint8> const riffBytes(riffHeader);
        Ark::ByteSwap::storeUInt32LE(riffBytes.subslice(0), static_cast<uint32>(Riff::FourCc::Riff));
        Ark::ByteSwap::storeUInt32LE(riffBytes.subslice(4), 4 + 24 + 8 + dataSize);
        Ark::ByteSwap::storeUInt32LE(riffBytes.subslice(8), static_cast<uint32>(FourCc::Wave));

        if (stream.write(riffHeader, 12) != 12)
        {
            return false;
        }

        uint8 fmtChunk[24];
        Ark::Collections::Slice<uint8> const fmtBytes(fmtChunk);
        Ark::ByteSwap::storeUInt32LE(fmtBytes.subslice(0), static_cast<uint32>(FourCc::Fmt));
        Ark::ByteSwap::storeUInt32LE(fmtBytes.subslice(4), 16);
        Ark::ByteSwap::storeUInt16LE(fmtBytes.subslice(8), audioFormat);
        Ark::ByteSwap::storeUInt16LE(fmtBytes.subslice(10), static_cast<uint16>(audio.channelCount));
        Ark::ByteSwap::storeUInt32LE(fmtBytes.subslice(12), static_cast<uint32>(audio.sampleRate));
        Ark::ByteSwap::storeUInt32LE(fmtBytes.subslice(16), static_cast<uint32>(byteRate));
        Ark::ByteSwap::storeUInt16LE(fmtBytes.subslice(20), static_cast<uint16>(blockAlign));
        Ark::ByteSwap::storeUInt16LE(fmtBytes.subslice(22), bitsPerSample);

        if (stream.write(fmtChunk, 24) != 24)
        {
            return false;
        }

        uint8 dataHeader[8];
        Ark::Collections::Slice<uint8> const dataBytes(dataHeader);
        Ark::ByteSwap::storeUInt32LE(dataBytes.subslice(0), static_cast<uint32>(FourCc::Data));
        Ark::ByteSwap::storeUInt32LE(dataBytes.subslice(4), dataSize);

        if (stream.write(dataHeader, 8) != 8)
        {
            return false;
        }

        return true;
    }

    bool WavEncoder::convertFloatToRaw(Vector<float> const& samples, Vector<uint8>& out, int32 bitsPerSample, int64 frameCount, int32 channelCount)
    {
        size_t const sampleCount = static_cast<size_t>(frameCount * channelCount);
        if (samples.getCount() < sampleCount)
        {
            return false;
        }

        if (bitsPerSample == 8)
        {
            out.resize(sampleCount);
            for (size_t i = 0; i < sampleCount; ++i)
            {
                float const v = std::clamp(samples[i], -1.0f, 1.0f);
                int const val = static_cast<int>(v * 127.0f) + 128;
                out[i] = static_cast<uint8>(std::clamp(val, 0, 255));
            }
        }
        else if (bitsPerSample == 16)
        {
            out.resize(sampleCount * 2);
            for (size_t i = 0; i < sampleCount; ++i)
            {
                float const v = std::clamp(samples[i], -1.0f, 1.0f);
                int16 const val = static_cast<int16>(v * 32767.0f);
                out[i * 2 + 0] = static_cast<uint8>(val & 0xFF);
                out[i * 2 + 1] = static_cast<uint8>((val >> 8) & 0xFF);
            }
        }
        else if (bitsPerSample == 24)
        {
            out.resize(sampleCount * 3);
            for (size_t i = 0; i < sampleCount; ++i)
            {
                float const v = std::clamp(samples[i], -1.0f, 1.0f);
                int32 const val = static_cast<int32>(v * 8388607.0f);
                out[i * 3 + 0] = static_cast<uint8>(val & 0xFF);
                out[i * 3 + 1] = static_cast<uint8>((val >> 8) & 0xFF);
                out[i * 3 + 2] = static_cast<uint8>((val >> 16) & 0xFF);
            }
        }
        else if (bitsPerSample == 32)
        {
            out.resize(sampleCount * 4);
            std::memcpy(out.asMutablePointer(), samples.asPointer(), sampleCount * sizeof(float));
        }
        else
        {
            return false;
        }

        return true;
    }
}

