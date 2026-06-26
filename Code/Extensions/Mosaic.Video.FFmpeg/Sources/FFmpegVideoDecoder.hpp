#pragma once

#include "Mosaic/Builtins/Data/Video.hpp"
#include "Mosaic/Core/Types.hpp"
#include "Mosaic/Data/VideoDecoder.hpp"

// Forward declarations of FFmpeg types
struct AVFormatContext;
struct AVCodecContext;
struct AVFrame;
struct AVPacket;
struct AVRational;
struct SwsContext;
struct SwrContext;

namespace Mosaic
{
    class FFmpegVideoDecoder final : public VideoDecoder
    {
    private:
        bool opened = false;
        String currentPath;
        Data::Video info{};

        // FFmpeg state
        AVFormatContext* fmt = nullptr;
        AVCodecContext* vdec = nullptr;
        AVCodecContext* adec = nullptr;
        int videoStream = -1;
        int audioStream = -1;
        SwsContext* sws = nullptr;
        AVFrame* frame = nullptr;
        AVFrame* aframe = nullptr;
        AVPacket* packet = nullptr;
        bool reachedEOF = false;
        int swsW = 0;
        int swsH = 0;
        SwrContext* swr = nullptr;

        Vector<AVPacket*> videoPktQueue;
        Vector<AVPacket*> audioPktQueue;

    public:
        FFmpegVideoDecoder();
        ~FFmpegVideoDecoder() override;

        ErrorResult<Data::DecoderError> decode() override;

        TypeId getTypeId() const override
        {
            return MOSAIC_TYPE_ID(Data::Video);
        }

        void const* getData() const override
        {
            return &info;
        }

        void close() override;
        bool seek(double timeSec) override;
        bool readNextVideoFrame(Data::VideoFrame& outFrame) override;
        bool readNextAudioChunk(Data::AudioChunk& outChunk, int maxFrames) override;

    private:
        void resetState();
        bool ensureSws(int srcW, int srcH, int srcPixFmt);
        bool readAndDistributePacket();
        static void freePacketQueue(Vector<AVPacket*>& q);
        static double toSeconds(long long ts, AVRational timebase);
    };
}
