#include "Mosaic/Platform/AudioService.hpp"

namespace Mosaic
{
    class WinAudioService final : public AudioService
    {
    public:
        bool play(float const* /*interleavedSamples*/, size_t /*numFrames*/, int /*sampleRate*/, int /*numChannels*/) override
        {
            return false;
        }
        void stop() override
        {
        }
        bool isPlaying() const override
        {
            return false;
        }
        double getPlaybackPositionSeconds() const override
        {
            return 0.0;
        }

        void setPlaybackRate(float /*rate*/) override
        {
        }
    };

    std::unique_ptr<AudioService> createPlatformAudioService()
    {
        return std::make_unique<WinAudioService>();
    }
}
