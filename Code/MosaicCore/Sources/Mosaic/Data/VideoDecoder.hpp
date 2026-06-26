#pragma once

#include "Mosaic/Builtins/Data/Video.hpp"
#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Data/Decoder.hpp"

namespace Mosaic
{
    class VideoDecoder : public Data::Decoder
    {
    public:
        virtual ~VideoDecoder() = default;

        virtual void close() = 0;

        virtual bool seek(double timeSec) = 0;

        virtual bool readNextVideoFrame(Data::VideoFrame& outFrame) = 0;

        virtual bool readNextAudioChunk(Data::AudioChunk& outChunk, int maxFrames) = 0;
    };
}
