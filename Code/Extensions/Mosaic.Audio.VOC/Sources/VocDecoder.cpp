#include "VocDecoder.hpp"

#include "Mosaic/Builtins/Data/Audio.hpp"
#include "Mosaic/Core/ByteOrder.hpp"
#include "Mosaic/Storage/Stream.hpp"

#include "VocStructures.hpp"

#include <algorithm>
#include <cstring>

namespace Mosaic::Voc
{
    ErrorResult<Data::DecoderError> VocDecoder::decode()
    {
        auto& source = getSource();
        if (source.stream == nullptr || !source.stream->canRead())
        {
            return Data::DecoderError::InvalidData;
        }

        VocHeader header;
        if (!source.stream->seek(0, StreamSeekOrigin::Begin) ||
            source.stream->read(&header, sizeof(header)) != sizeof(header))
        {
            return Data::DecoderError::InvalidData;
        }

        if (std::memcmp(header.magic, MagicString, MagicStringLength) != 0)
        {
            return Data::DecoderError::InvalidData;
        }

        uint16 const expectedCheck = static_cast<uint16>(~header.version + 0x1234);
        if (header.versionCheck != expectedCheck)
        {
            return Data::DecoderError::InvalidData;
        }

        if (!source.stream->seek(header.dataOffset, StreamSeekOrigin::Begin))
        {
            return Data::DecoderError::InvalidData;
        }

        audio = std::make_unique<Data::Audio>();
        int64 totalSamples = 0;
        int32 sampleRate = 11025;
        int32 channels = 1;
        int32 bits = 8;
        uint8 codecType = 0;
        
        uint16 extendedTimeConstant = 0;
        uint8 extendedPackingMethod = 0;
        uint8 extendedMode = 0;

        while (true)
        {
            BlockHeader blockHdr;
            if (source.stream->read(&blockHdr, sizeof(blockHdr)) != sizeof(blockHdr))
            {
                break;
            }

            if (blockHdr.type == static_cast<uint8>(BlockType::Terminator))
            {
                break;
            }

            uint32 const blockSize = readBlockSize(blockHdr.size);
            int64 const blockStart = source.stream->getPosition();

            if (blockHdr.type == static_cast<uint8>(BlockType::Extended))
            {
                ExtendedBlock ext;
                if (source.stream->read(&ext, sizeof(ext)) == sizeof(ext))
                {
                    extendedTimeConstant = ext.timeConstant;
                    extendedPackingMethod = ext.packingMethod;
                    extendedMode = ext.mode;
                }
            }
            else if (blockHdr.type == static_cast<uint8>(BlockType::SoundData))
            {
                SoundDataBlock soundData;
                if (source.stream->read(&soundData, sizeof(soundData)) != sizeof(soundData))
                {
                    break;
                }

                if (extendedTimeConstant != 0)
                {
                    sampleRate = calculateSampleRate(0, extendedTimeConstant >> 8);
                    codecType = extendedPackingMethod;
                    channels = (extendedMode & 0x01) ? 2 : 1;
                    extendedTimeConstant = 0;
                }
                else
                {
                    sampleRate = calculateSampleRate(soundData.frequencyDivisor, 0);
                    codecType = soundData.codec;
                    channels = 1;
                }
                
                bits = 8;

                int64 const blockDataOffset = source.stream->getPosition();
                uint32 const dataBytes = blockSize - sizeof(SoundDataBlock);
                
                dataBlocks.append({blockDataOffset, static_cast<int64>(dataBytes)});
                totalSamples += static_cast<int64>(dataBytes);
            }
            else if (blockHdr.type == static_cast<uint8>(BlockType::SoundDataContinuation))
            {
                int64 const blockDataOffset = source.stream->getPosition();
                
                dataBlocks.append({blockDataOffset, static_cast<int64>(blockSize)});
                totalSamples += static_cast<int64>(blockSize);
            }
            else if (blockHdr.type == static_cast<uint8>(BlockType::NewSoundData))
            {
                NewSoundDataBlock newData;
                if (source.stream->read(&newData, sizeof(newData)) != sizeof(newData))
                {
                    break;
                }

                sampleRate = newData.sampleRate;
                bits = newData.bitsPerSample;
                channels = newData.channels;
                codecType = static_cast<uint8>(newData.codec);

                int64 const blockDataOffset = source.stream->getPosition();
                uint32 const dataBytes = blockSize - sizeof(NewSoundDataBlock);
                int32 const bytesPerSample = bits / 8;
                if (bytesPerSample > 0 && channels > 0)
                {
                    dataBlocks.append({blockDataOffset, static_cast<int64>(dataBytes)});
                    totalSamples += static_cast<int64>(dataBytes) / static_cast<int64>(bytesPerSample);
                }
            }

            source.stream->seek(blockStart + blockSize, StreamSeekOrigin::Begin);
        }

        audio->sampleRate = sampleRate;
        audio->channelCount = channels;
        audio->bitsPerSample = bits;
        audio->frameCount = (channels > 0) ? (totalSamples / channels) : 0;
        codec = codecType;

        audio->sourceFormat = (bits == 8) ? Data::SampleFormat::Int8 : (bits == 16) ? Data::SampleFormat::Int16 : Data::SampleFormat::Unknown;

        return makeSuccess<Data::DecoderError>();
    }

    Data::Audio const* VocDecoder::getAudio() const
    {
        return audio.get();
    }

    Result<Data::RawAudioBuffer, Data::DecoderError> VocDecoder::getRawFrames(int64 startFrame, int64 frameCount)
    {
        if (audio == nullptr)
        {
            return Data::DecoderError::InvalidData;
        }

        auto& source = getSource();
        if (source.stream == nullptr || !source.stream->canRead())
        {
            return Data::DecoderError::InvalidData;
        }

        if (startFrame < 0 || startFrame >= audio->frameCount)
        {
            return Data::DecoderError::InvalidData;
        }

        int64 const actualFrameCount = std::min(frameCount, audio->frameCount - startFrame);
        if (actualFrameCount <= 0)
        {
            return Data::DecoderError::InvalidData;
        }

        int32 const bytesPerSample = audio->bitsPerSample / 8;
        int32 const bytesPerFrame = bytesPerSample * audio->channelCount;
        int64 const startByte = startFrame * bytesPerFrame;
        int64 const totalBytes = actualFrameCount * bytesPerFrame;

        Data::RawAudioBuffer rawBuffer;
        rawBuffer.data.reserve(static_cast<size_t>(totalBytes));
        rawBuffer.sampleRate = audio->sampleRate;
        rawBuffer.channelCount = audio->channelCount;
        rawBuffer.bitsPerSample = audio->bitsPerSample;
        rawBuffer.startFrame = startFrame;
        rawBuffer.frameCount = actualFrameCount;

        int64 currentByte = 0;
        int64 remainingBytes = totalBytes;

        for (auto const& block : dataBlocks)
        {
            int64 const blockStart = currentByte;
            int64 const blockEnd = currentByte + block.size;

            if (startByte >= blockEnd)
            {
                currentByte = blockEnd;
                continue;
            }

            if (startByte + totalBytes <= blockStart)
            {
                break;
            }

            int64 const readStart = std::max(int64{0}, startByte - blockStart);
            int64 const readEnd = std::min(block.size, startByte + totalBytes - blockStart);
            int64 const readSize = readEnd - readStart;

            if (readSize > 0)
            {
                Vector<uint8> blockData;
                blockData.resize(static_cast<size_t>(readSize));

                if (!source.stream->seek(block.offset + readStart, StreamSeekOrigin::Begin) ||
                    source.stream->read(blockData.asMutablePointer(), readSize) != static_cast<usize>(readSize))
                {
                    return Data::DecoderError::InvalidData;
                }

                rawBuffer.data.append(blockData.begin(), blockData.end());
                remainingBytes -= readSize;
            }

            currentByte = blockEnd;

            if (remainingBytes <= 0)
            {
                break;
            }
        }

        if (rawBuffer.data.getCount() != static_cast<size_t>(totalBytes))
        {
            return Data::DecoderError::InvalidData;
        }

        return rawBuffer;
    }

    Result<Data::AudioBuffer, Data::DecoderError> VocDecoder::decodeFrames(int64 startFrame, int64 frameCount)
    {
        auto rawResult = getRawFrames(startFrame, frameCount);
        if (rawResult.isError())
        {
            return rawResult.getError();
        }

        auto const& rawBuffer = rawResult.getValue();

        Data::AudioBuffer buffer;
        buffer.sampleRate = rawBuffer.sampleRate;
        buffer.channelCount = rawBuffer.channelCount;
        buffer.startFrame = rawBuffer.startFrame;
        buffer.frameCount = rawBuffer.frameCount;

        if (!convertToFloat(rawBuffer.data, buffer.samples, codec, audio->bitsPerSample))
        {
            return Data::DecoderError::InvalidData;
        }

        return buffer;
    }

    bool VocDecoder::convertToFloat(Vector<uint8> const& raw, Vector<float>& out, uint8 codecType, int32 bitsPerSample)
    {
        size_t const n = raw.getCount();

        if (codecType == static_cast<uint8>(Codec::Pcm8Unsigned) || bitsPerSample == 8)
        {
            for (size_t i = 0; i < n; ++i)
            {
                float v = static_cast<float>(static_cast<int>(raw[i]) - 128) / 128.0f;
                out.append(v);
            }
            return true;
        }
        else if (codecType == static_cast<uint8>(Codec::Pcm16Signed) || bitsPerSample == 16)
        {
            if (n % 2 != 0)
            {
                return false;
            }
            for (size_t i = 0; i < n; i += 2)
            {
                int16 s = static_cast<int16>(raw[i] | (static_cast<int16>(raw[i + 1]) << 8));
                out.append(static_cast<float>(s) / 32768.0f);
            }
            return true;
        }

        return false;
    }
}

