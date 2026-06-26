#pragma once

#include "TtsProvider.hpp"

namespace Mosaic
{
    class MacTtsProvider final : public TtsProvider
    {
    private:
        // Opaque handle to Objective-C AVSpeechSynthesizer to keep it alive across calls
        void* synthRef = nullptr;
        // Opaque handle to Objective-C delegate object
        void* delegateRef = nullptr;

    public:
        MacTtsProvider() = default;

        bool initialize()
        {
            return true;
        }

        void finalize();

        Vector<String> getAvailableVoices() const override;
        Vector<String> getSupportedLanguages() const override;
        String getVoiceDisplayName(String const& voiceIdentifier) const override;
        String getVoiceLanguage(String const& voiceIdentifier) const override;
        bool getVoiceInfo(String const& voiceIdentifier, TtsVoiceInfo& outInfo) const override;
        // Rely on base-class filtering for getAvailableVoicesForLanguage
        Vector<String> getAvailableStyles(String const& language, String const& voiceIdentifier) const override;
        bool synthesizeToPCM(String const& text, TtsSynthesisParameters const& parameters, TtsAudioPcm& outPCM) override;

        bool canPlay() const override
        {
            return true;
        }

        bool play(String const& text, TtsSynthesisParameters const& parameters) override;
        void stopPlay() override;
        bool isPlaying() const override;

        MOSAIC_DERIVED_TYPE_INFO(MacTtsProvider, TtsProvider)
        MOSAIC_TYPE_DISPLAY_NAME("macOS")
    };
}
