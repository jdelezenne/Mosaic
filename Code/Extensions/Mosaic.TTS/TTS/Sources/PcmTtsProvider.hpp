#pragma once

#include "TtsProvider.hpp"

#include "Mosaic/Platform/AudioService.hpp"

namespace Mosaic
{
    class PcmTtsProvider final : public TtsProvider
    {
    private:
        bool initialized = false;
        std::unique_ptr<AudioService> audio;

    public:
        PcmTtsProvider()
        {
        }

        bool initialize() override;
        void finalize() override;

        Vector<String> getAvailableVoices() const override;
        Vector<String> getSupportedLanguages() const override;
        bool synthesizeToPCM(String const& text, TtsSynthesisParameters const& parameters, TtsAudioPcm& outPCM) override;

        bool canPlay() const override
        {
            return true;
        }

        bool play(String const& text, TtsSynthesisParameters const& parameters) override;
        void stopPlay() override;
        bool isPlaying() const override;

        MOSAIC_DERIVED_TYPE_INFO(PcmTtsProvider, TtsProvider)
        MOSAIC_TYPE_DISPLAY_NAME("PCM Audio")
    };
}
