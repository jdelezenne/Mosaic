#include "PcmTtsProvider.hpp"

#include "Mosaic/Core/MathUtilities.hpp"
#include "Mosaic/Platform/AudioService.hpp"

#include <cmath>

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(PcmTtsProvider)

    bool PcmTtsProvider::initialize()
    {
        audio = createPlatformAudioService();
        if (audio)
        {
            audio->initialize();
        }
        initialized = true;
        return true;
    }

    void PcmTtsProvider::finalize()
    {
        if (initialized)
        {
            stopPlay();
        }

        if (audio)
        {
            audio->finalize();
            audio.reset();
        }
        initialized = false;
    }

    Vector<String> PcmTtsProvider::getAvailableVoices() const
    {
        return {};
    }

    Vector<String> PcmTtsProvider::getSupportedLanguages() const
    {
        return {};
    }

    bool PcmTtsProvider::synthesizeToPCM(String const& text, TtsSynthesisParameters const& parameters, TtsAudioPcm& outPCM)
    {
        // Stub: render simple tone per character, not real TTS
        int const sr = parameters.sampleRate > 0 ? parameters.sampleRate : 22050;
        int const ch = (parameters.numChannels == 2) ? 2 : 1;
        double const rate = parameters.speakingRate > 0.01f ? parameters.speakingRate : 1.0f;
        float const gain = parameters.volume <= 0.0f ? 0.0f : (parameters.volume > 1.0f ? 1.0f : parameters.volume);

        double const secondsPerChar = 0.08 / rate;  // rough pacing
        int const framesPerChar = static_cast<int>(secondsPerChar * sr);
        if (framesPerChar <= 0)
        {
            return false;
        }

        int totalFrames = static_cast<int>(text.getCount()) * framesPerChar;
        if (totalFrames <= 0)
        {
            totalFrames = framesPerChar * 2;
        }

        outPCM.sampleRate = sr;
        outPCM.numChannels = ch;
        outPCM.numFrames = totalFrames;
        outPCM.samples.replaceAll(static_cast<size_t>(totalFrames * ch), 0.0f);

        double pitchSemis = parameters.pitchShiftSemiTones;
        size_t write = 0;
        for (char c : text)
        {
            // map ascii to base frequency range 180..360 Hz
            int ci = static_cast<unsigned char>(c);
            double base = 180.0 + (static_cast<double>(ci % 64) / 63.0) * 180.0;
            double freq = base * std::pow(2.0, pitchSemis / 12.0);
            if (c == ' ')
            {
                freq = 0.0;
            }

            double phase = 0.0;
            double const dphi = (freq > 0.0) ? (2.0 * static_cast<double>(Mosaic::MathUtilities::Pi) * freq / static_cast<double>(sr)) : 0.0;

            for (int i = 0; i < framesPerChar && write < outPCM.samples.getCount(); ++i)
            {
                float s = 0.0f;
                if (freq > 0.0)
                {
                    // simple triangle wave for softer tone
                    double t = phase / (2.0 * static_cast<double>(Mosaic::MathUtilities::Pi));
                    double tri = 2.0 * std::abs(2.0 * (t - std::floor(t + 0.5))) - 1.0;  // -1..+1
                    s = static_cast<float>(tri) * gain * 0.25f;
                    phase += dphi;
                }
                outPCM.samples[write++] = s;
                if (ch == 2 && write < outPCM.samples.getCount())
                {
                    outPCM.samples[write++] = s;
                }
            }
        }
        return outPCM.getIsValid();
    }

    bool PcmTtsProvider::play(String const& text, TtsSynthesisParameters const& parameters)
    {
        if (!initialized || !audio)
        {
            return false;
        }

        TtsAudioPcm pcm;
        if (!synthesizeToPCM(text, parameters, pcm) || !pcm.getIsValid())
        {
            return false;
        }

        // Set up completion callback to notify when playback finishes
        // The AudioService doesn't have completion callbacks, so we'll handle this
        // by monitoring the playback state in the parent view

        audio->setVolume(1.0f);
        audio->setLooping(false);
        audio->play(pcm.samples.asPointer(), static_cast<size_t>(pcm.numFrames), pcm.sampleRate, pcm.numChannels);

        return true;
    }

    void PcmTtsProvider::stopPlay()
    {
        if (audio)
        {
            audio->stop();
        }
    }

    bool PcmTtsProvider::isPlaying() const
    {
        return audio && audio->isPlaying();
    }
}
