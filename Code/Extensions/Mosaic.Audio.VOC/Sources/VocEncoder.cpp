#include "VocEncoder.hpp"
#include "VocStructures.hpp"

#include "Mosaic/Core/ByteOrder.hpp"
#include "Mosaic/Storage/Stream.hpp"

namespace Mosaic::Voc
{
    ErrorResult<Data::EncoderError> VocEncoder::encode()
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
            targetBits = 8;
        }

        if (targetBits != 8 && targetBits != 16)
        {
            targetBits = 16;
        }

        if (!writeHeader(*context.stream))
        {
            return Data::EncoderError::IoError;
        }

        Vector<uint8> rawData;
        auto framesResult = audioDecoder->decodeFrames(0, audio->frameCount);
        if (framesResult.isError())
        {
            return Data::EncoderError::InvalidInput;
        }

        auto const& floatSamples = framesResult.getValue().samples;
        if (!convertFloatToRaw(floatSamples, rawData, targetBits, audio->frameCount, audio->channelCount))
        {
            return Data::EncoderError::InvalidInput;
        }

        if (!writeNewSoundDataBlock(*context.stream, *audio, targetBits, rawData))
        {
            return Data::EncoderError::IoError;
        }

        uint8 terminator = static_cast<uint8>(BlockType::Terminator);
        if (context.stream->write(&terminator, 1) != 1)
        {
            return Data::EncoderError::IoError;
        }

        return makeSuccess<Data::EncoderError>();
    }

    bool VocEncoder::writeHeader(Stream& stream)
    {
        VocHeader header;
        std::memcpy(header.magic, MagicString, MagicStringLength);
        header.dataOffset = sizeof(VocHeader);
        header.version = Version110;
        header.versionCheck = static_cast<uint16>(~header.version + 0x1234);

        return stream.write(&header, sizeof(header)) == sizeof(header);
    }

    bool VocEncoder::writeNewSoundDataBlock(Stream& stream, Data::Audio const& audio, int32 bitsPerSample, Vector<uint8> const& rawData)
    {
        BlockHeader blockHdr;
        blockHdr.type = static_cast<uint8>(BlockType::NewSoundData);
        
        uint32 const blockSize = sizeof(NewSoundDataBlock) + static_cast<uint32>(rawData.getCount());
        writeBlockSize(blockHdr.size, blockSize);

        if (stream.write(&blockHdr, sizeof(blockHdr)) != sizeof(blockHdr))
        {
            return false;
        }

        NewSoundDataBlock newData;
        newData.sampleRate = static_cast<uint32>(audio.sampleRate);
        newData.bitsPerSample = static_cast<uint8>(bitsPerSample);
        newData.channels = static_cast<uint8>(audio.channelCount);
        newData.codec = (bitsPerSample == 8) ? static_cast<uint16>(Codec::Pcm8Unsigned) : static_cast<uint16>(Codec::Pcm16Signed);
        std::memset(newData.reserved, 0, sizeof(newData.reserved));

        if (stream.write(&newData, sizeof(newData)) != sizeof(newData))
        {
            return false;
        }

        return stream.write(rawData.asPointer(), rawData.getCount()) == rawData.getCount();
    }

    bool VocEncoder::convertFloatToRaw(Vector<float> const& samples, Vector<uint8>& out, int32 bitsPerSample, int64 frameCount, int32 channelCount)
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
        else
        {
            return false;
        }

        return true;
    }
}
