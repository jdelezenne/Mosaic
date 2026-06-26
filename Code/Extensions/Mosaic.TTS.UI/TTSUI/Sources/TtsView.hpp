#pragma once

#include "Mosaic/UI/ToolView.hpp"

#include "TtsSettingsView.hpp"

namespace Mosaic
{
    enum class TTSPlaybackState
    {
        Stopped,
        PlayingPreview,
        PlayingGenerated
    };

    class TTSView final : public UI::ToolView
    {
    private:
        TtsSettingsView settings;
        TTSPlaybackState playbackState = TTSPlaybackState::Stopped;

    public:
        TTSView() = default;

        ~TTSView() override
        {
            finalize();
        }

        bool initialize() override;
        void finalize() override;

    protected:
        void renderContent() override;
        void renderToolBar() override;

    private:
        void handlePlayButton();
        void handleGenerateButton();
        void handleStopButton();
        void openSettings();

    public:
        void stopPlayback();
    };
}
