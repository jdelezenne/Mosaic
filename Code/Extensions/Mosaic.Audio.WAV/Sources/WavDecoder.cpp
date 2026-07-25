#include "WavDecoder.hpp"
#include "Riff.hpp"
#include "WavStructures.hpp"

#include "Mosaic/Builtins/Data/Audio.hpp"
#include "Mosaic/Storage/BinaryReader.hpp"
#include "Mosaic/Storage/MemoryStream.hpp"
#include "Mosaic/Storage/Stream.hpp"

namespace Mosaic::Wav
{
    ErrorResult<Data::DecoderError> WavDecoder::decode()
    {
        auto& source = getSource();
        if (source.stream == nullptr || !source.stream->canRead())
        {
            return Data::DecoderError::InvalidData;
        }

        Riff::Chunk riff = {};
        if (Riff::readChunkHeader(*source.stream, 0, riff) == false || riff.id != static_cast<uint32>(Riff::FourCc::Riff) || riff.type != static_cast<uint32>(Wav::FourCc::Wave))
        {
            return Data::DecoderError::InvalidData;
        }

        int64 const end = riff.dataOffset + static_cast<int64>(riff.size) - static_cast<int64>(Riff::fourCCSize);

        Riff::Chunk fmt = {};
        if (Riff::findChunk(*source.stream, static_cast<uint32>(Wav::FourCc::Fmt), riff.dataOffset, end, fmt) == false)
        {
            return Data::DecoderError::InvalidData;
        }
        if (Riff::readChunkData(*source.stream, fmt, fmtData) < sizeof(Wav::WaveFormatEx))
        {
            return Data::DecoderError::InvalidData;
        }

        MemoryStream fmtStream(fmtData);
        BinaryReader fmtReader(fmtStream, Ark::ByteOrder::LittleEndian);

        uint16 channelCount;
        uint32 sampleRate;

        if (!fmtReader.readUInt16(audioFormat) ||
            !fmtReader.readUInt16(channelCount) ||
            !fmtReader.readUInt32(sampleRate))
        {
            return Data::DecoderError::InvalidData;
        }

        uint32 avgBytesPerSec;
        if (!fmtReader.readUInt32(avgBytesPerSec))
        {
            return Data::DecoderError::InvalidData;
        }

        if (!fmtReader.readUInt16(blockAlign) || !fmtReader.readUInt16(bitsPerSample))
        {
            return Data::DecoderError::InvalidData;
        }

        uint16 validBitsPerSample = 0;
        uint32 channelMask = 0;
        bool extensibleFloat = false;
        if (fmtData.getCount() >= sizeof(Wav::WaveFormatEx) + sizeof(uint16))
        {
            uint16 cbSize;
            if (!fmtReader.readUInt16(cbSize))
            {
                cbSize = 0;
            }

            if (audioFormat == static_cast<uint16>(Wav::AudioFormat::Extensible) && fmtData.getCount() >= sizeof(Wav::WaveFormatExtensible))
            {
                auto const* wfex = reinterpret_cast<Wav::WaveFormatExtensible const*>(fmtData.asPointer());
                validBitsPerSample = wfex->validBitsPerSample;
                channelMask = wfex->channelMask;
                if (std::memcmp(wfex->subFormat, Wav::subformatIeeeFloat, 16) == 0)
                {
                    extensibleFloat = true;
                }
            }
            else if (audioFormat == static_cast<uint16>(Wav::AudioFormat::MsAdpcm))
            {
                if (!fmtReader.readUInt16(adpcmSamplesPerBlock))
                {
                    return Data::DecoderError::InvalidData;
                }
                
                uint16 numCoef = 0;
                if (!fmtReader.readUInt16(numCoef))
                {
                    return Data::DecoderError::InvalidData;
                }
                
                adpcmCoefficients.reserve(static_cast<usize>(numCoef) * 2);
                for (uint16 i = 0; i < numCoef; ++i)
                {
                    int16 coef1 = 0;
                    int16 coef2 = 0;
                    if (!fmtReader.readInt16(coef1) || !fmtReader.readInt16(coef2))
                    {
                        return Data::DecoderError::InvalidData;
                    }
                    adpcmCoefficients.append(coef1);
                    adpcmCoefficients.append(coef2);
                }
            }
        }

        if (Riff::findChunk(*source.stream, static_cast<uint32>(Wav::FourCc::Data), riff.dataOffset, end, dataChunk) == false)
        {
            return Data::DecoderError::InvalidData;
        }

        uint64 dataSize64 = 0;
        Riff::Chunk ds64 = {};
        if (Riff::findChunk(*source.stream, static_cast<uint32>(Riff::FourCc::Ds64), riff.dataOffset, end, ds64))
        {
            Vector<uint8> ds;
            if (Riff::readChunkData(*source.stream, ds64, ds) >= sizeof(Riff::Ds64Chunk))
            {
                auto const* d = reinterpret_cast<Riff::Ds64Chunk const*>(ds.asPointer());
                dataSize64 = d->dataSize;
            }
        }

        audio = std::make_unique<Data::Audio>();
        audio->sampleRate = static_cast<int32>(sampleRate);
        audio->channelCount = static_cast<int32>(channelCount);
        uint64 const dataBytes = (dataSize64 > 0) ? dataSize64 : static_cast<uint64>(dataChunk.size);
        
        if (audioFormat == static_cast<uint16>(Wav::AudioFormat::MsAdpcm) || 
            audioFormat == static_cast<uint16>(Wav::AudioFormat::ImaAdpcm) ||
            audioFormat == static_cast<uint16>(Wav::AudioFormat::Mulaw) ||
            audioFormat == static_cast<uint16>(Wav::AudioFormat::Alaw))
        {
            audio->frameCount = 0;
        }
        else
        {
            int32 const bytesPerSample = bitsPerSample / 8;
            audio->frameCount = (channelCount > 0 && bytesPerSample > 0) ? static_cast<int64>(dataBytes / (static_cast<uint64>(channelCount) * static_cast<uint64>(bytesPerSample))) : 0;
        }
        
        audio->bitsPerSample = static_cast<int32>(bitsPerSample);
        audio->sourceFormat = (bitsPerSample == 8) ? Data::SampleFormat::Int8 : (bitsPerSample == 16)                                                                                     ? Data::SampleFormat::Int16
                                                                          : (bitsPerSample == 24)                                                                                         ? Data::SampleFormat::Int24
                                                                          : (bitsPerSample == 32 && (audioFormat == static_cast<uint16>(Wav::AudioFormat::IeeeFloat) || extensibleFloat)) ? Data::SampleFormat::Float32
                                                                          : (bitsPerSample == 64 && (audioFormat == static_cast<uint16>(Wav::AudioFormat::IeeeFloat) || extensibleFloat)) ? Data::SampleFormat::Float64
                                                                          : (bitsPerSample == 32)                                                                                         ? Data::SampleFormat::Int32
                                                                                                                                                                                          : Data::SampleFormat::Unknown;
        audio->validBitsPerSample = static_cast<int32>(validBitsPerSample);
        audio->channelMask = channelMask;

        Riff::Chunk list = {};
        if (Riff::findChunk(*source.stream, static_cast<uint32>(Riff::FourCc::List), riff.dataOffset, end, list))
        {
            Riff::enumerateChildren(
                *source.stream,
                list,
                [&](Riff::Chunk const& child)
                    {
                        if (child.hasType)
                        {
                            return true;
                        }

                        Vector<uint8> v;
                        if (Riff::readChunkData(*source.stream, child, v) > 0)
                        {
                            String key = Riff::fourCCToString(child.id);
                            String val(reinterpret_cast<char const*>(v.asPointer()), reinterpret_cast<char const*>(v.asPointer()) + v.getCount());
                            while (!val.isEmpty() && (val.back() == '\0' || val.back() == '\n' || val.back() == '\r'))
                            {
                                val.removeLast();
                            }
                            audio->metadata[key] = val;
                        }
                        return true;
                    });
        }

        Riff::Chunk fact = {};
        if (Riff::findChunk(*source.stream, static_cast<uint32>(Wav::FourCc::Fact), riff.dataOffset, end, fact))
        {
            Vector<uint8> f;
            if (Riff::readChunkData(*source.stream, fact, f) >= sizeof(Wav::FactChunk))
            {
                auto const* fc = reinterpret_cast<Wav::FactChunk const*>(f.asPointer());
                uint32 sampleCount = fc->sampleCount;
                if (sampleCount > 0 && audio->channelCount > 0)
                {
                    audio->frameCount = static_cast<int64>(sampleCount);
                }
            }
        }

        Riff::Chunk id3 = {};
        if (Riff::findChunk(*source.stream, Riff::makeFourCC('I', 'D', '3', ' '), riff.dataOffset, end, id3))
        {
            audio->metadata["ID3"] = StringUtilities::toString(static_cast<uint64>(id3.size));
        }

        return makeSuccess<Data::DecoderError>();
    }

    Data::Audio const* WavDecoder::getAudio() const
    {
        return audio.get();
    }

    Result<Data::RawAudioBuffer, Data::DecoderError> WavDecoder::getRawFrames(int64 startFrame, int64 frameCount)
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

        Data::RawAudioBuffer rawBuffer;
        rawBuffer.sampleRate = audio->sampleRate;
        rawBuffer.channelCount = audio->channelCount;
        rawBuffer.bitsPerSample = audio->bitsPerSample;

        if (audioFormat == static_cast<uint16>(Wav::AudioFormat::MsAdpcm))
        {
            if (startFrame != 0)
            {
                return Data::DecoderError::NotSupported;
            }

            usize const bytesToRead = static_cast<usize>(dataChunk.size);
            rawBuffer.data.resize(bytesToRead);
            rawBuffer.startFrame = 0;
            rawBuffer.frameCount = audio->frameCount;

            if (!source.stream->seek(dataChunk.dataOffset, StreamSeekOrigin::Begin) ||
                source.stream->read(rawBuffer.data.asMutablePointer(), bytesToRead) != bytesToRead)
            {
                return Data::DecoderError::InvalidData;
            }
        }
        else
        {
            int32 const bytesPerSample = bitsPerSample / 8;
            int64 const byteOffset = dataChunk.dataOffset + (startFrame * audio->channelCount * bytesPerSample);
            usize const bytesToRead = static_cast<usize>(actualFrameCount * audio->channelCount * bytesPerSample);

            rawBuffer.data.resize(bytesToRead);
            rawBuffer.startFrame = startFrame;
            rawBuffer.frameCount = actualFrameCount;

            if (!source.stream->seek(byteOffset, StreamSeekOrigin::Begin) ||
                source.stream->read(rawBuffer.data.asMutablePointer(), bytesToRead) != bytesToRead)
            {
                return Data::DecoderError::InvalidData;
            }
        }

        return rawBuffer;
    }

    bool WavDecoder::convertRawToFloat(Vector<uint8> const& raw, Vector<float>& out, int64 frameCount) const
    {
        usize const n = raw.getCount();

        if (audio->sourceFormat == Data::SampleFormat::Float32 && bitsPerSample == 32)
        {
            usize const count = static_cast<usize>(frameCount) * static_cast<usize>(audio->channelCount);
            out.resize(count);
            std::memcpy(out.asMutablePointer(), raw.asPointer(), std::min<usize>(n, count * sizeof(float)));
            return true;
        }
        else if (audio->sourceFormat == Data::SampleFormat::Float64 && bitsPerSample == 64)
        {
            usize const count = static_cast<usize>(frameCount) * static_cast<usize>(audio->channelCount);
            out.resize(count);
            usize const totalSamples = std::min(count, n / sizeof(double));
            double const* src = reinterpret_cast<double const*>(raw.asPointer());
            for (usize i = 0; i < totalSamples; ++i)
            {
                out[i] = static_cast<float>(src[i]);
            }
            return true;
        }
        else if (bitsPerSample == 8)
        {
            for (usize i = 0; i < n; ++i)
            {
                float v = static_cast<float>(static_cast<int>(raw[i]) - 128) / 128.0f;
                out.append(v);
            }
            return true;
        }
        else if (bitsPerSample == 16 && n % 2 == 0)
        {
            for (usize i = 0; i < n; i += 2)
            {
                int16 s = static_cast<int16>(raw[i] | (static_cast<int16>(raw[i + 1]) << 8));
                out.append(static_cast<float>(s) / 32768.0f);
            }
            return true;
        }
        else if (bitsPerSample == 24 && n % 3 == 0)
        {
            for (usize i = 0; i < n; i += 3)
            {
                int32 s = static_cast<int32>(static_cast<int32>(static_cast<int8>(raw[i + 2])) << 16) |
                          (static_cast<int32>(raw[i + 1]) << 8) |
                          static_cast<int32>(raw[i]);
                float v = static_cast<float>(s) / 8388608.0f;
                out.append(v);
            }
            return true;
        }
        else if (bitsPerSample == 32 && audioFormat == 1 && n % 4 == 0)
        {
            for (usize i = 0; i < n; i += 4)
            {
                int32 s = static_cast<int32>(raw[i] |
                                             (static_cast<int32>(raw[i + 1]) << 8) |
                                             (static_cast<int32>(raw[i + 2]) << 16) |
                                             (static_cast<int32>(raw[i + 3]) << 24));
                float v = static_cast<float>(s) / 2147483648.0f;
                out.append(v);
            }
            return true;
        }

        return false;
    }

    static inline float mulawToFloat(uint8 u)
    {
        u = ~u;
        int sign = ((u & 0x80u) != 0u) ? -1 : 1;
        int exponent = (u >> 4) & 0x07;
        int mantissa = u & 0x0F;
        int magnitude = ((mantissa << 4) + 0x08) << exponent;
        float v = static_cast<float>(magnitude) / 32635.0f;
        return static_cast<float>(sign) * v;
    }

    static inline float alawToFloat(uint8 a)
    {
        a ^= 0x55;
        int sign = ((a & 0x80u) != 0u) ? -1 : 1;
        int exponent = (a >> 4) & 0x07;
        int mantissa = a & 0x0F;
        int magnitude = (mantissa << 4) + 8;
        if (exponent != 0)
        {
            magnitude = (magnitude + 0x100) << (exponent - 1);
        }
        float v = static_cast<float>(magnitude) / 32768.0f;
        return static_cast<float>(sign) * v;
    }

    void WavDecoder::convertMulawToFloat(Vector<uint8> const& raw, Vector<float>& out) const
    {
        usize const n = raw.getCount();
        out.reserve(n);
        for (usize i = 0; i < n; ++i)
        {
            out.append(mulawToFloat(raw[i]));
        }
    }

    void WavDecoder::convertAlawToFloat(Vector<uint8> const& raw, Vector<float>& out) const
    {
        usize const n = raw.getCount();
        out.reserve(n);
        for (usize i = 0; i < n; ++i)
        {
            out.append(alawToFloat(raw[i]));
        }
    }

    void WavDecoder::convertMsAdpcmToFloat(Vector<uint8> const& raw, Vector<float>& out) const
    {
        if (audio == nullptr || blockAlign == 0 || adpcmSamplesPerBlock == 0)
        {
            return;
        }

        int32 const numChannels = audio->channelCount;
        if (numChannels <= 0 || numChannels > 2)
        {
            return;
        }

        usize const dataSize = raw.getCount();
        usize blockOffset = 0;

        while (blockOffset < dataSize)
        {
            usize const remainingBytes = dataSize - blockOffset;
            usize const blockSize = std::min<usize>(blockAlign, remainingBytes);
            
            usize const minBlockSize = static_cast<usize>(numChannels) * 7;
            if (blockSize < minBlockSize)
            {
                break;
            }

            uint8 const* blockData = raw.asPointer() + blockOffset;
            usize pos = 0;

            struct ChannelState
            {
                uint8 predictor;
                int16 delta;
                int16 sample1;
                int16 sample2;
            };

            ChannelState channels[2] = {};

            for (int32 ch = 0; ch < numChannels; ++ch)
            {
                channels[ch].predictor = blockData[pos++];
                usize const maxPredictor = adpcmCoefficients.getCount() / 2;
                if (channels[ch].predictor >= maxPredictor)
                {
                    channels[ch].predictor = 0;
                }
            }

            for (int32 ch = 0; ch < numChannels; ++ch)
            {
                channels[ch].delta = static_cast<int16>(blockData[pos] | (blockData[pos + 1] << 8));
                pos += 2;
            }

            for (int32 ch = 0; ch < numChannels; ++ch)
            {
                channels[ch].sample1 = static_cast<int16>(blockData[pos] | (blockData[pos + 1] << 8));
                pos += 2;
            }

            for (int32 ch = 0; ch < numChannels; ++ch)
            {
                channels[ch].sample2 = static_cast<int16>(blockData[pos] | (blockData[pos + 1] << 8));
                pos += 2;
            }

            for (int32 ch = 0; ch < numChannels; ++ch)
            {
                out.append(static_cast<float>(channels[ch].sample2) / 32768.0f);
            }
            for (int32 ch = 0; ch < numChannels; ++ch)
            {
                out.append(static_cast<float>(channels[ch].sample1) / 32768.0f);
            }

            usize samplesDecoded = 2;
            while (pos < blockSize && samplesDecoded < adpcmSamplesPerBlock)
            {
                for (int32 ch = 0; ch < numChannels && pos < blockSize; ++ch)
                {
                    uint8 nibbles = blockData[pos++];
                    
                    for (int nib = 0; nib < 2 && samplesDecoded < adpcmSamplesPerBlock; ++nib)
                    {
                        int8 nibble = static_cast<int8>((nib == 0) ? ((nibbles >> 4) & 0x0F) : (nibbles & 0x0F));
                        if ((nibble & 0x08) != 0)
                        {
                            nibble = static_cast<int8>(nibble - 0x10);
                        }

                        usize const coefIdx = static_cast<usize>(channels[ch].predictor) * 2;
                        int16 const coef1 = adpcmCoefficients[coefIdx];
                        int16 const coef2 = adpcmCoefficients[coefIdx + 1];

                        int32 predictor = (static_cast<int32>(channels[ch].sample1) * coef1 +
                                          static_cast<int32>(channels[ch].sample2) * coef2) / 256;
                        predictor += static_cast<int32>(nibble) * channels[ch].delta;

                        if (predictor > 32767)
                        {
                            predictor = 32767;
                        }
                        else if (predictor < -32768)
                        {
                            predictor = -32768;
                        }

                        channels[ch].sample2 = channels[ch].sample1;
                        channels[ch].sample1 = static_cast<int16>(predictor);

                        out.append(static_cast<float>(predictor) / 32768.0f);

                        static constexpr int16 adaptTable[] = {
                            230, 230, 230, 230, 307, 409, 512, 614,
                            768, 614, 512, 409, 307, 230, 230, 230
                        };
                        
                        int32 newDelta = (static_cast<int32>(channels[ch].delta) * adaptTable[nibble & 0x0F]) / 256;
                        if (newDelta < 16)
                        {
                            newDelta = 16;
                        }
                        channels[ch].delta = static_cast<int16>(newDelta);

                        if (nib == 0 || numChannels == 1)
                        {
                            samplesDecoded++;
                        }
                    }
                }
            }

            blockOffset += blockAlign;
        }
    }

    Result<Data::AudioBuffer, Data::DecoderError> WavDecoder::decodeFrames(int64 startFrame, int64 frameCount)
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

        if (audioFormat == static_cast<uint16>(Wav::AudioFormat::Mulaw))
        {
            convertMulawToFloat(rawBuffer.data, buffer.samples);
        }
        else if (audioFormat == static_cast<uint16>(Wav::AudioFormat::Alaw))
        {
            convertAlawToFloat(rawBuffer.data, buffer.samples);
        }
        else if (audioFormat == static_cast<uint16>(Wav::AudioFormat::MsAdpcm))
        {
            convertMsAdpcmToFloat(rawBuffer.data, buffer.samples);
        }
        else if (!convertRawToFloat(rawBuffer.data, buffer.samples, rawBuffer.frameCount))
        {
            return Data::DecoderError::InvalidData;
        }

        return buffer;
    }
}
