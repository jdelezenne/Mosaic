#pragma once

#include "Mosaic/UI/Common.hpp"
#include "Mosaic/UI/DropdownButton.hpp"
#include "Mosaic/UI/ToolView.hpp"

#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/Foundation.hpp"

#include <atomic>
#include <mutex>

namespace Mosaic
{
}
namespace Mosaic
{
    class AudioService;
}

namespace Mosaic
{
    class CameraService;

    class CameraView final : public UI::ToolView
    {
    public:
        CameraView();
        ~CameraView() override;

        bool initialize() override;
        void finalize() override;
        protected:
    void renderContent() override;
        void renderToolBar() override;
        void onActivate() override;
        void onDeactivate() override;

    private:
        bool initialized = false;
        std::unique_ptr<CameraService> service;

        uint32 previewTextureId = 0;
        int previewWidth = 0;
        int previewHeight = 0;

        Vector<uint8_t> lastFrame;
        int frameWidth = 0;
        int frameHeight = 0;

        std::mutex frameMutex;

        bool hasNewFrame = false;
        bool mirrorred = true;
        std::atomic<bool> acceptFrames{false};
        bool shuttingDown = false;

        UI::DropdownButton optionsDropdown;
        UI::DropdownButton effectsDropdown;

        int captureTimerSec = 0;
        bool enableFlash = true;
        bool enableShutterSound = true;
        bool showCountdownOverlay = true;

        enum class FlashScope
        {
            View,
            Window,
        };
        FlashScope flashScope = FlashScope::Window;

        bool capturePending = false;
        double captureTriggerTime = 0.0;

        // Effects
        enum class Effect
        {
            None,
            Grayscale,
            Sepia,
            Pixelate,
            Thermal,
            XRay,
            ChromaticAberration,
            CRT,
            NightVision,
            Halftone
        };
        Effect currentEffect = Effect::None;
        Vector<uint8_t> effectFrame;
        unsigned int fxProgram = 0;
        unsigned int fxFbo = 0;
        unsigned int fxTex = 0;
        int fxW = 0;
        int fxH = 0;
        int effectPixelSize = 64;
        float chromaticStrength = 0.008f;
        float chromaticRadius = 0.85f;
        float crtScanIntensity = 0.35f;
        float crtCurvature = 0.12f;
        float nightVisionGain = 2.0f;
        float nightVisionNoise = 0.12f;
        int halftoneDotSizePx = 12;
        float halftoneAngleDeg = 45.0f;
        float halftoneContrast = 1.0f;

        // Flash effect when taking a snapshot
        bool flashActive = false;
        double flashStartTime = 0.0;
        float flashDuration = 0.18f;

        void renderOptionsMenu();

        // Audio shutter
        std::unique_ptr<AudioService> audio;
        Vector<float> shutterSoundBuffer;  // interleaved stereo
        int shutterSampleRate = 44100;
        int shutterChannels = 2;
        int shutterNumFrames = 0;
        void ensureShutterSound();

        struct Snapshot
        {
            Vector<uint8_t> rgba;
            int width = 0;
            int height = 0;
            uint32 textureId = 0;
            Snapshot() = default;
            ~Snapshot()
            {
                if (textureId != 0)
                {
                    unsigned int t = textureId;
                    glDeleteTextures(1, &t);
                }
            }
            Snapshot(Snapshot&& other) noexcept
                : rgba(std::move(other.rgba))
                , width(other.width)
                , height(other.height)
                , textureId(other.textureId)
            {
                other.width = 0;
                other.height = 0;
                other.textureId = 0;
            }
            Snapshot& operator=(Snapshot&& other) noexcept
            {
                if (this != &other)
                {
                    // Release current
                    if (textureId != 0)
                    {
                        unsigned int t = textureId;
                        glDeleteTextures(1, &t);
                    }
                    rgba = std::move(other.rgba);
                    width = other.width;
                    height = other.height;
                    textureId = other.textureId;
                    other.width = 0;
                    other.height = 0;
                    other.textureId = 0;
                }
                return *this;
            }
            Snapshot(Snapshot const&) = delete;
            Snapshot& operator=(Snapshot const&) = delete;
        };
        Vector<Snapshot> snapshots;
        int hoveredSnapshot = -1;
        int contextSnapshot = -1;
        int selectedSnapshot = -1;
        bool scrollSnapshotsToEnd = false;

        void onFrame(uint8_t const* rgbaPixels, int width, int height);
        void updateTexture();
        void updateTextureFromPendingFrame();
        void releaseTexture();
        void applyGrayscaleCPU(Vector<uint8_t>& rgba, int width, int height);
        void renderEffectsMenu();
        bool createFxShader();
        void ensureFxResources(int width, int height);
        void destroyFxResources();
        unsigned int applyEffectPass(unsigned int srcTexture, int width, int height, int mode);
        void applyEffectToSnapshot(Snapshot& s);
        void renderEffectToRGBA(Vector<uint8_t>& rgba, int width, int height, int mode);
    };
}
