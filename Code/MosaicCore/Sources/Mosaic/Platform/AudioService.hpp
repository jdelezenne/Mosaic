#pragma once

#include "Mosaic/Core/Types.hpp"

#include "Mosaic/Core/Pointers.hpp"

namespace Mosaic
{
    class AudioService
    {
    public:
        virtual ~AudioService() = default;

        // Lifecycle
        virtual bool initialize() = 0;
        virtual void finalize() = 0;

        // Playback of interleaved float32 PCM in [-1,1]
        virtual bool play(float const* interleavedSamples, size_t numFrames, int32 sampleRate, int32 numChannels) = 0;

        // Queue a chunk for streaming playback (best-effort). Implementations may start playback automatically if not playing.
        virtual bool queue(
            [[maybe_unused]] float const* interleavedSamples,
            [[maybe_unused]] size_t numFrames,
            [[maybe_unused]] int32 sampleRate,
            [[maybe_unused]] int32 numChannels)
        {
            return false;
        }

        virtual void stop() = 0;
        virtual bool isPlaying() const = 0;

        virtual double getPlaybackPositionSeconds() const = 0;

        // Volume controls (0..1 recommended range)
        virtual void setMuted([[maybe_unused]] bool mute)
        {
        }

        virtual void setVolume([[maybe_unused]] float volume)
        {
        }

        // Looping control (applies to next play or immediately if implementation supports)
        virtual void setLooping([[maybe_unused]] bool loop)
        {
        }

        // Stereo pan (-1..+1). Implementations may ignore for mono.
        virtual void setPan([[maybe_unused]] float pan)
        {
        }

        // Per-channel mute for stereo; ignored if implementation cannot support
        virtual void setChannelMute([[maybe_unused]] bool leftMuted, [[maybe_unused]] bool rightMuted)
        {
        }

        // Playback rate (1.0 = normal). Implementations may ignore.
        virtual void setPlaybackRate([[maybe_unused]] float rate)
        {
        }
    };

    std::unique_ptr<AudioService> createPlatformAudioService();
}
