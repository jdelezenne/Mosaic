#pragma once

#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/Providers/Provider.hpp"

#include <functional>

namespace Mosaic
{
    struct TtsSynthesisParameters final
    {
        // Desired PCM output parameters
        int sampleRate = 22050;            // Hz
        int numChannels = 1;               // mono by default; 1 or 2 supported
        float speakingRate = 1.0f;         // 0.5..2.0 typical
        float pitchShiftSemiTones = 0.0f;  // +/- in semitones
        float volume = 1.0f;               // linear gain 0..1 (clamped by synth)
        String voice;                      // empty = default voice
        String language;                   // BCP-47 like "en-US" if applicable
        HashMap<String, String> extra;     // engine-specific options
    };

    struct TtsAudioPcm final
    {
        Vector<float> samples;  // interleaved float32 PCM in [-1, 1]
        int sampleRate = 0;
        int numChannels = 0;
        int numFrames = 0;

        bool getIsValid() const
        {
            return sampleRate > 0 && (numChannels == 1 || numChannels == 2) && numFrames > 0 && !samples.isEmpty();
        }
    };

    enum class TtsVoiceGender
    {
        Unknown = 0,
        Male,
        Female,
    };

    enum class TtsVoiceQuality
    {
        Default = 0,
        Enhanced,
        Premium,
    };

    struct TtsVoiceInfo final
    {
        String identifier;
        String name;
        String language;
        TtsVoiceGender gender = TtsVoiceGender::Unknown;
        TtsVoiceQuality quality = TtsVoiceQuality::Default;
    };

    // Callback type for playback completion
    using TtsPlaybackCompletionCallback = std::function<void()>;

    // Interface for text-to-speech engine providers
    class MOSAIC_API TtsProvider : public Provider
    {
        MOSAIC_DERIVED_TYPE_INFO(TtsProvider, Provider)

        using TtsStreamingCallback = std::function<void(
            float const* interleavedSamples,
            size_t numFrames,
            int sampleRate,
            int numChannels)>;

    protected:
        TtsProvider() = default;
        TtsPlaybackCompletionCallback completionCallback;

    public:
        ~TtsProvider() override = default;

        // Capabilities
        virtual Vector<String> getAvailableVoices() const = 0;     // engine-defined identifiers
        virtual Vector<String> getSupportedLanguages() const = 0;  // e.g., ["en-US", "fr-FR"]

        // Optional: return voices supported for a specific language.
        // Default filters getAvailableVoices() using getVoiceLanguage().
        virtual Vector<String> getAvailableVoicesForLanguage(String const& language) const
        {
            if (language.isEmpty())
            {
                return getAvailableVoices();
            }

            auto voicesAll = getAvailableVoices();
            Vector<String> filtered;
            filtered.reserve(voicesAll.getCount());

            auto getBase = [](String const& loc) -> String
            {
                size_t posDash = loc.findFirstOf('-');
                size_t posUnd = loc.findFirstOf('_');
                size_t pos = std::min(posDash == String::noPosition ? loc.getCount() : posDash,
                                      posUnd == String::noPosition ? loc.getCount() : posUnd);
                return loc.substring(0, pos);
            };

            bool reqIsSpecific = (language.findFirstOf('-') != String::noPosition) || (language.findFirstOf('_') != String::noPosition);
            String reqBase = getBase(language);

            for (auto const& vid : voicesAll)
            {
                String vlang = getVoiceLanguage(vid);
                if (vlang.isEmpty())
                {
                    // Keep provider default available
                    filtered.append(vid);
                    continue;
                }

                if (reqIsSpecific)
                {
                    // Require exact tag match when a specific locale (e.g., fr-FR) is chosen
                    if (vlang == language)
                    {
                        filtered.append(vid);
                    }
                }
                else
                {
                    // Base language chosen (e.g., "fr"): accept all variants with same base
                    if (getBase(vlang) == reqBase)
                    {
                        filtered.append(vid);
                    }
                }
            }

            return filtered;
        }

        // Optional: human-friendly display name for a voice identifier
        virtual String getVoiceDisplayName(String const& voiceIdentifier) const
        {
            return voiceIdentifier;
        }

        // Optional: language tag for a voice identifier (e.g., "en-US"). Default unknown.
        virtual String getVoiceLanguage(String const& voiceIdentifier) const
        {
            (void)voiceIdentifier;
            return String();
        }

        // Optional: metadata for a voice identifier
        virtual bool getVoiceInfo(String const& voiceIdentifier, TtsVoiceInfo& outInfo) const
        {
            outInfo.identifier = voiceIdentifier;
            outInfo.name = getVoiceDisplayName(voiceIdentifier);
            outInfo.language = getVoiceLanguage(voiceIdentifier);
            outInfo.gender = TtsVoiceGender::Unknown;
            outInfo.quality = TtsVoiceQuality::Default;
            return false;
        }

        // Optional: styles for a given language/voice (e.g., "Default", "Cheerful", "Narration")
        virtual Vector<String> getAvailableStyles(
            [[maybe_unused]] String const& language,
            [[maybe_unused]] String const& voiceIdentifier) const
        {
            return {};
        }

        // Optional: display name for a style identifier
        virtual String getStyleDisplayName(String const& styleIdentifier) const
        {
            if (styleIdentifier.isEmpty())
            {
                return String("Default");
            }

            return styleIdentifier;
        }

        // Capability: does this provider support styles? Default: false
        virtual bool supportsStyles() const
        {
            return false;
        }

        virtual bool synthesizeToPCM(String const& text, TtsSynthesisParameters const& parameters, TtsAudioPcm& outPCM) = 0;

        virtual bool synthesizeStreaming(
            [[maybe_unused]] String const& text,
            [[maybe_unused]] TtsSynthesisParameters const& parameters,
            [[maybe_unused]] TtsStreamingCallback onChunk)
        {
            return false;
        }

        virtual bool canPlay() const
        {
            return false;
        }

        virtual bool play(
            [[maybe_unused]] String const& text,
            [[maybe_unused]] TtsSynthesisParameters const& parameters)
        {
            return false;
        }

        virtual void stopPlay()
        {
        }

        // Set callback to be invoked when playback completes
        virtual void setPlaybackCompletionCallback(TtsPlaybackCompletionCallback callback)
        {
            completionCallback = std::move(callback);
        }

        // Check if provider is currently playing audio
        virtual bool isPlaying() const
        {
            return false;
        }
    };

}
