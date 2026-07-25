#pragma once

#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Platform/AudioService.hpp"
#include "Mosaic/Providers/MusicProvider.hpp"
#include "Mosaic/UI/View.hpp"

namespace Mosaic
{
    class MusicView final : public DocumentView
    {
    private:
        MusicProvider* musicProvider;  // Non-owning; owned by ExtensionService ProviderService

        MusicInfo info{};

        // Playback
        std::unique_ptr<AudioService> audio;
        bool playing = false;
        float gain = 1.0f;
        AudioData pcm;
        bool pcmReady = false;

    public:
        MusicView(, MusicProvider* provider);
        ~MusicView() override;

        bool initialize() override;
        void finalize() override;
        void render() override;

    private:
        void startPlayback();
        void stopPlayback();
        void ensurePCM();
    };
}
