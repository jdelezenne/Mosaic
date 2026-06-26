#pragma once

#include "Mosaic/Builtins/Data/Audio.hpp"
#include "Mosaic/Platform/AudioService.hpp"
#include "Mosaic/UI/PreviewProvider.hpp"

namespace Mosaic
{
    class AudioDecoder;
}

namespace Mosaic::UI
{
    struct AudioPreviewPanel final : public UI::PreviewPanel
    {
    private:
        SharedPtr<Data::Decoder> decoder;
        Mosaic::AudioDecoder* audioDecoder = nullptr;
        Data::Audio const* audio = nullptr;
        
        Vector<float> waveformData;
        bool dataLoaded = false;
        
        UniquePtr<AudioService> audioService;
        bool isPlaying = false;
        bool isPaused = false;
        float volume = 1.0f;
        double playbackStartTime = 0.0;
        double pausedPosition = 0.0;
        bool showVolumeSlider = false;
        bool shouldAutoPlay = false;

    public:
        ~AudioPreviewPanel() override;

        bool load(Data::DataHandle const& handle) override;
        void render(ImVec2 avail, UI::PreviewRenderMode renderMode, UI::PreviewBackgroundMode backgroundMode) override;

    private:
        void generateWaveformData();
        void drawWaveform(ImVec2 const& pos, ImVec2 const& size);
        void renderPlaybackControls(ImVec2 const& pos, ImVec2 const& size, bool hovered);
        void updatePlaybackState();
        void startPlayback();
        void pausePlayback();
        void resumePlayback();
        void stopPlayback();
        void togglePlayPause();
    };
}

