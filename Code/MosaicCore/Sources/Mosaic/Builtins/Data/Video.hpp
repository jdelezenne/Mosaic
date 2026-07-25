#pragma once

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/TypeInfo/TypeInfo.hpp"
#include "Mosaic/Core/Foundation.hpp"

#include <functional>

namespace Mosaic::Data
{
    struct VideoFrame
    {
        Image image;
        double ptsSec = 0.0;  // presentation timestamp in seconds

        MOSAIC_TYPE_INFO(VideoFrame)
        MOSAIC_FIELD(image)
        MOSAIC_FIELD(ptsSec)
    };

    struct Video
    {
        int width = 0;
        int height = 0;
        double fps = 0.0;
        double durationSec = 0.0;
        bool hasAudio = false;
        int audioSampleRate = 0;
        int audioChannels = 0;

        // Optional preview frames decoded eagerly (e.g., first few frames)
        Vector<VideoFrame> previewFrames;

        MOSAIC_TYPE_INFO(Video)
        MOSAIC_FIELD(width)
        MOSAIC_FIELD(height)
        MOSAIC_FIELD(fps)
        MOSAIC_FIELD(durationSec)
        MOSAIC_FIELD(hasAudio)
        MOSAIC_FIELD(audioSampleRate)
        MOSAIC_FIELD(audioChannels)
        MOSAIC_FIELD(previewFrames)
    };

    struct AudioChunk
    {
        // Interleaved float32 PCM in [-1, 1]
        Vector<float> samples;
        int numChannels = 0;
        int sampleRate = 0;
        double ptsSec = 0.0;
        double durationSec = 0.0;

        MOSAIC_TYPE_INFO(AudioChunk)
        MOSAIC_FIELD(samples)
        MOSAIC_FIELD(numChannels)
        MOSAIC_FIELD(sampleRate)
        MOSAIC_FIELD(ptsSec)
        MOSAIC_FIELD(durationSec)
    };

    struct VideoStream
    {
        using ReadFrameCallback = std::function<bool(VideoFrame& outFrame)>;
        using SeekCallback = std::function<bool(double targetPtsSec)>;
        ReadFrameCallback readFrame;
        SeekCallback seek;
    };

    struct AudioStream
    {
        using ReadChunkCallback = std::function<bool(AudioChunk& outChunk, int maxFrames)>;
        using SeekCallback = std::function<bool(double targetPtsSec)>;
        ReadChunkCallback readChunk;
        SeekCallback seek;
    };

    struct VideoContainer
    {
        Video info;
        std::shared_ptr<VideoStream> video;
        std::shared_ptr<AudioStream> audio;
    };
}
