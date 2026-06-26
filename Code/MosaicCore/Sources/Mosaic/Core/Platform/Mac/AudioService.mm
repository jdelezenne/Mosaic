#include "Mosaic/Platform/AudioService.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

#include <AudioToolbox/AudioToolbox.h>

namespace Mosaic
{
    constexpr int32 maxBuffers = 3;

    struct MacAudioState final
    {
        AudioQueueRef queue = nullptr;
        AudioQueueBufferRef buffers[maxBuffers] = {};
        float const* sourceData = nullptr;
        size_t totalFrames = 0;
        size_t currentFrame = 0;
        int32 sampleRate = 0;
        int32 channelCount = 0;
        float volume = 1.0f;
        float pan = 0.0f;
        float playbackRate = 1.0f;
        bool muted = false;
        bool leftMuted = false;
        bool rightMuted = false;
        bool isPlaying = false;
        bool looping = false;
        double startTime = 0.0;
        size_t framesPlayed = 0;
    };

    static void audioQueueCallback(void* userData, AudioQueueRef queue, AudioQueueBufferRef buffer)
    {
        auto* state = static_cast<MacAudioState*>(userData);
        if (state == nullptr || state->sourceData == nullptr)
        {
            return;
        }

        size_t const framesRemaining = state->totalFrames - state->currentFrame;
        if (framesRemaining == 0)
        {
            if (state->looping)
            {
                state->currentFrame = 0;
            }
            else
            {
                AudioQueueStop(queue, static_cast<Boolean>(false));
                state->isPlaying = false;
                return;
            }
        }

        size_t const framesToCopy = std::min(framesRemaining, buffer->mAudioDataBytesCapacity / sizeof(float) / static_cast<size_t>(state->channelCount));
        size_t const samplesToCopy = framesToCopy * static_cast<size_t>(state->channelCount);
        float const* src = state->sourceData + state->currentFrame * state->channelCount;
        float* dst = static_cast<float*>(buffer->mAudioData);

        for (size_t i = 0; i < samplesToCopy; ++i)
        {
            float sample = src[i];

            if (state->muted)
            {
                sample = 0.0f;
            }
            else
            {
                if (state->channelCount == 2)
                {
                    size_t const channel = i % 2;
                    if ((channel == 0 && state->leftMuted) || (channel == 1 && state->rightMuted))
                    {
                        sample = 0.0f;
                    }
                    else if (state->pan != 0.0f)
                    {
                        if (channel == 0)
                        {
                            sample *= (state->pan < 0.0f) ? 1.0f : (1.0f - state->pan);
                        }
                        else
                        {
                            sample *= (state->pan > 0.0f) ? 1.0f : (1.0f + state->pan);
                        }
                    }
                }

                sample *= state->volume;
            }

            dst[i] = std::min(std::max(sample, -1.0f), 1.0f);
        }

        buffer->mAudioDataByteSize = static_cast<UInt32>(samplesToCopy * sizeof(float));
        state->currentFrame += framesToCopy;
        state->framesPlayed += framesToCopy;

        AudioQueueEnqueueBuffer(queue, buffer, 0, nullptr);
    }

    class MacAudioService final : public AudioService
    {
    private:
        MacAudioState state;

    public:
        ~MacAudioService() override
        {
            finalize();
        }

        bool initialize() override
        {
            return true;
        }

        void finalize() override
        {
            stop();
        }

        bool play(float const* interleavedSamples, size_t numFrames, int32 sampleRate, int32 numChannels) override
        {
            stop();

            if (interleavedSamples == nullptr || numFrames == 0 || sampleRate <= 0 || numChannels <= 0)
            {
                return false;
            }

            AudioStreamBasicDescription format = {};
            format.mSampleRate = static_cast<Float64>(sampleRate);
            format.mFormatID = kAudioFormatLinearPCM;
            format.mFormatFlags = kLinearPCMFormatFlagIsFloat | kAudioFormatFlagIsPacked;
            format.mBytesPerPacket = sizeof(float) * static_cast<UInt32>(numChannels);
            format.mFramesPerPacket = 1;
            format.mBytesPerFrame = sizeof(float) * static_cast<UInt32>(numChannels);
            format.mChannelsPerFrame = static_cast<UInt32>(numChannels);
            format.mBitsPerChannel = 32;

            OSStatus status = AudioQueueNewOutput(&format, audioQueueCallback, &state, nullptr, nullptr, 0, &state.queue);
            if (status != noErr || state.queue == nullptr)
            {
                return false;
            }

            if (state.playbackRate != 1.0f)
            {
                UInt32 propValue = 1;
                AudioQueueSetProperty(state.queue, kAudioQueueProperty_EnableTimePitch, &propValue, sizeof(propValue));

                Float32 rate = state.playbackRate;
                AudioQueueSetParameter(state.queue, kAudioQueueParam_PlayRate, rate);
            }

            state.sourceData = interleavedSamples;
            state.totalFrames = numFrames;
            state.currentFrame = 0;
            state.sampleRate = sampleRate;
            state.channelCount = numChannels;
            state.framesPlayed = 0;

            size_t const bufferFrames = static_cast<size_t>(sampleRate) / 10;
            UInt32 const bufferSize = static_cast<UInt32>(bufferFrames * sizeof(float) * static_cast<size_t>(numChannels));

            for (int i = 0; i < maxBuffers; ++i)
            {
                status = AudioQueueAllocateBuffer(state.queue, bufferSize, &state.buffers[i]);
                if (status != noErr)
                {
                    AudioQueueDispose(state.queue, static_cast<Boolean>(true));
                    state.queue = nullptr;
                    return false;
                }

                audioQueueCallback(&state, state.queue, state.buffers[i]);
            }

            AudioQueueTimelineRef timeline = nullptr;
            AudioQueueCreateTimeline(state.queue, &timeline);

            status = AudioQueueStart(state.queue, nullptr);
            if (status != noErr)
            {
                AudioQueueDispose(state.queue, static_cast<Boolean>(true));
                state.queue = nullptr;
                return false;
            }

            state.isPlaying = true;
            state.startTime = 0.0;

            AudioTimeStamp timestamp = {};
            Boolean discontinuity = static_cast<Boolean>(false);
            if (AudioQueueGetCurrentTime(state.queue, timeline, &timestamp, &discontinuity) == noErr)
            {
                state.startTime = timestamp.mSampleTime / static_cast<double>(sampleRate);
            }

            if (timeline != nullptr)
            {
                AudioQueueDisposeTimeline(state.queue, timeline);
            }

            return true;
        }

        void stop() override
        {
            if (state.queue != nullptr)
            {
                AudioQueueStop(state.queue, static_cast<Boolean>(true));
                AudioQueueDispose(state.queue, static_cast<Boolean>(true));
                state.queue = nullptr;
            }

            state.isPlaying = false;
            state.sourceData = nullptr;
            state.totalFrames = 0;
            state.currentFrame = 0;
            state.framesPlayed = 0;
        }

        bool isPlaying() const override
        {
            return state.isPlaying;
        }

        double getPlaybackPositionSeconds() const override
        {
            if (state.sampleRate <= 0)
            {
                return 0.0;
            }

            return static_cast<double>(state.framesPlayed) / static_cast<double>(state.sampleRate);
        }

        void setMuted(bool mute) override
        {
            state.muted = mute;
        }

        void setVolume(float volume) override
        {
            state.volume = std::min(std::max(volume, 0.0f), 2.0f);
        }

        void setLooping(bool loop) override
        {
            state.looping = loop;
        }

        void setPan(float pan) override
        {
            state.pan = std::min(std::max(pan, -1.0f), 1.0f);
        }

        void setChannelMute(bool leftMuted, bool rightMuted) override
        {
            state.leftMuted = leftMuted;
            state.rightMuted = rightMuted;
        }

        void setPlaybackRate(float rate) override
        {
            state.playbackRate = std::min(std::max(rate, 0.25f), 4.0f);

            if (state.queue != nullptr)
            {
                UInt32 propValue = 1;
                AudioQueueSetProperty(state.queue, kAudioQueueProperty_EnableTimePitch, &propValue, sizeof(propValue));

                Float32 queueRate = state.playbackRate;
                AudioQueueSetParameter(state.queue, kAudioQueueParam_PlayRate, queueRate);
            }
        }
    };

    std::unique_ptr<AudioService> createPlatformAudioService()
    {
        return std::make_unique<MacAudioService>();
    }
}
