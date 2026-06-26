#pragma once

#include "Mosaic/Builtins/Data/Video.hpp"
#include "Mosaic/Core/Deque.hpp"
#include "Mosaic/Data/VideoDecoder.hpp"
#include "Mosaic/Platform/AudioService.hpp"
#include "Mosaic/UI/DocumentView.hpp"

namespace Mosaic
{
    class VideoView final : public UI::DocumentView
    {
    private:
        std::shared_ptr<VideoDecoder> decoder;
        Data::Video info{};
        bool loaded = false;

        // Playback state
        bool playing = false;
        double playheadSec = 0.0;
        bool loop = false;

        // Audio
        std::unique_ptr<AudioService> audio;
        bool audioInitialized = false;
        float volume = 1.0f;
        bool muted = false;

        // Frame buffer
        Data::VideoFrame currentFrame{};
        unsigned int frameTextureId = 0;

        // Recent frame buffer for instant prev-frame stepping
        Deque<Data::VideoFrame> recentFrames;
        size_t recentFramesMax = 16;

    public:
        VideoView();
        ~VideoView() override;

        bool load() override;
        bool initialize() override;
        void finalize() override;
        void update() override;

    private:
        void renderToolBar() override;
        void renderStatusBar() override;
        void renderContent() override;

    private:
        void renderPlaybackControls(float width);
        void updatePlayback(float dt);
        void uploadFrameTexture(Data::Image const& imageBuffer);
        void destroyFrameTexture();
        void pushRecentFrame(Data::VideoFrame const& frame);
        bool showPreviousBufferedFrame();
        void showFrame(Data::VideoFrame const& frame);
    };
}
