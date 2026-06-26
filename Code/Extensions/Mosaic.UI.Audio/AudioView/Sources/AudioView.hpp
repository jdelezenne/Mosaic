#pragma once

#include "Mosaic/Builtins/Data/Audio.hpp"
#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Data/DataService.hpp"
#include "Mosaic/Platform/AudioService.hpp"
#include "Mosaic/UI/DocumentView.hpp"

namespace Mosaic
{
    class SystemService;
    class AudioDecoder;

    class AudioView final : public UI::DocumentView
    {
    private:
        Data::Audio audio;
        AudioDecoder* decoder = nullptr;
        Vector<float> cachedSamples;
        bool loaded = false;

        UniquePtr<AudioService> audioService;

        // Waveform cache
        Vector<float> previewWaveform;
        int previewChannels = 0;
        int sampleRate = 0;
        int64 numFrames = 0;
        // Stereo envelope cache (downsampled per-chunk min/max)
        Vector<float> leftEnvMin;
        Vector<float> leftEnvMax;
        Vector<float> rightEnvMin;
        Vector<float> rightEnvMax;
        size_t envelopePoints = 0;

        // UI state
        bool playing = false;
        float zoom = 1.0f;          // horizontal zoom factor
        float scroll = 0.0f;        // 0..1 horizontal scroll
        float gain = 1.0f;          // waveform amplitude (visual)
        float volume = 1.0f;        // playback volume 0..1
        float pan = 0.0f;           // -1 left .. 0 center .. +1 right (stereo only)
        float playbackRate = 1.0f;  // 0.25x .. 4x
        bool loop = false;
        bool muted = false;
        bool muteLeft = false;
        bool muteRight = false;

        // Playback timing (best-effort)
        double playbackStartSeconds = 0.0;  // seconds since epoch when playback started (reserved)
        int64 pausedFrameOffset = 0;        // frames already played (for resume)
        int64 startFrameOffset = 0;         // frames at current playback start
        double uiPlaySeconds = 0.0;         // UI-tracked elapsed seconds since last start

        // UI panels
        bool infoVisible = false;
        float infoWidth = 280.0f;
        int viewMode = 0;  // 0 waveform, 1 dB, 2 both

        // Docking
        bool dockingInitialized = false;
        ImGuiID dockSpaceId = 0;
        ImGuiID leftDockId = 0;
        ImGuiID rightDockId = 0;
        ImGuiID centerDockId = 0;
        ImGuiID bottomDockId = 0;
        ImGuiWindowClass windowClass{};
        bool windowClassInitialized = false;

        // Spectrum analyzer state
        int analyzerFFTSize = 1024;        // must be power of two
        float analyzerSmoothing = 0.85f;   // 0..1, higher = slower decay
        float analyzerUpdateTimer = 0.0f;  // seconds since last update
        Vector<float> analyzerWindow;      // Hann window
        Vector<float> analyzerSpectrum;    // normalized 0..1, size = FFTSize/2
        bool analyzerInitialized = false;

        // Spectrogram state
        bool spectrogramInitialized = false;
        int spectrogramFFTSize = 1024;        // power of two
        int spectrogramRows = 256;            // number of vertical bins to draw
        int spectrogramCapacity = 1024;       // number of time columns stored
        float spectrogramUpdateTimer = 0.0f;  // seconds since last column
        float spectrogramUpdateRate = 60.0f;  // columns per second
        Vector<float> spectrogramWindow;      // Hann window
        Vector<float> spectrogramScratch;     // magnitudes for one FFT slice (N/2)
        Vector<float> spectrogramData;        // ring buffer: rows * capacity, values 0..1
        int spectrogramWriteColumn = 0;       // ring head
        int spectrogramColumnsFilled = 0;

        // Levels (peak/RMS) state
        float levelPeak[2] = {0.0f, 0.0f};
        float levelPeakHold[2] = {0.0f, 0.0f};
        float levelRMS[2] = {0.0f, 0.0f};
        float levelHoldDecayPerSecond = 0.8f;  // linear fall per second in normalized magnitude
        float levelRmsSmoothing = 0.90f;       // 0..1 exponential smoothing
        float levelWindowSeconds = 0.050f;     // analysis window for peak/RMS

        // Seeking state
        bool isSeeking = false;
        bool wasPlayingBeforeSeek = false;

    public:
        AudioView();
        ~AudioView() override;

        bool initialize() override;
        void finalize() override;
        bool load() override;

        void onKeyPressed(int key, int mods) override;

        void registerViewSettings(UI::ViewSettings& settings) override;
        void saveViewState(UI::ViewSettings const& settings) const override;
        void loadViewState(UI::ViewSettings const& settings) override;

    protected:
        void update() override;
        void renderToolBar() override;
        void renderStatusBar() override;
        void renderContent() override;

    private:
        void drawWaveform(Vector<float> const& mono, float height);
        void drawTimeRuler(float width);
        void ensureWaveform();
        void buildStereoEnvelope();
        void startPlayback();
        void stopPlayback();
        void pausePlayback();
        void handleInput(float contentWidth);
        Vector<float> generatePreviewWaveform(size_t maxPoints) const;

        // Docked panels
        void renderWaveformPanel();
        void renderInfoPanel();
        void renderAnalyzerPanel();
        void renderSpectrogramPanel();
        void renderLevelsPanel();
        void renderStatusbar();

        // Analyzer helpers
        void ensureAnalyzer();
        void updateAnalyzerSpectrum(float deltaTime);
        void clearAnalyzer();

        // Spectrogram helpers
        void ensureSpectrogram();
        void updateSpectrogram(float deltaTime);
        void clearSpectrogram();

        // Levels helpers
        void updateLevels(float deltaTime);
        void clearLevels();
    };
}
