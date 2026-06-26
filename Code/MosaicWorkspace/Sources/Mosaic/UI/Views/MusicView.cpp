#include "Mosaic/UI/Views/MusicView.hpp"

#include "Mosaic/UI/Common.hpp"
#include "Mosaic/UI/ImGui.hpp"

namespace Mosaic
{
    MusicView::MusicView(, MusicProvider* provider)
        : DocumentView(id, "Music", "🎵")
        , musicProvider(provider)
    {
    }

    MusicView::~MusicView()
    {
        finalize();
    }

    bool MusicView::initialize()
    {
        if (musicProvider == nullptr)
        {
            return false;
        }
        loaded = musicProvider->loadMusic(musicPath);
        if (loaded)
        {
            info = musicProvider->getMusicInfo();
        }
        audio = createPlatformAudioService();
        if (audio)
            audio->initialize();
        return loaded;
    }

    void MusicView::finalize()
    {
        if (musicProvider != nullptr && musicProvider->getIsMusicLoaded())
        {
            musicProvider->unloadMusic();
        }

        if (audio)
        {
            audio->finalize();
            audio.reset();
        }
    }

    void MusicView::render()
    {
        if (!loaded)
        {
            ImGui::text("No music loaded");
            return;
        }
        ImGui::text(musicPath);
        ImGui::separator();
        if (!info.title.isEmpty())
            ImGui::TextFormat("Title: {}", info.title);
        if (!info.artist.isEmpty())
            ImGui::TextFormat("Artist: {}", info.artist);
        if (!info.album.isEmpty())
            ImGui::TextFormat("Album: {}", info.album);
        ImGui::TextFormat("Tracks: {}", info.numTracks);
        if (info.ppq > 0)
            ImGui::TextFormat("PPQ: {}", info.ppq);
        if (info.tempoBPM > 0.0)
            ImGui::TextFormat("Tempo: {:.2f} BPM", info.tempoBPM);

        ImGui::separator();
        ensurePCM();
        if (ImGui::button(playing ? "Pause" : "Play"))
        {
            if (playing)
                stopPlayback();
            else
                startPlayback();
        }
        ImGui::sameLine();
        if (ImGui::button("Stop"))
        {
            stopPlayback();
        }
        ImGui::sameLine();
        ImGui::SliderFloat("Gain", &gain, 0.0f, 2.0f, "%.2f");
    }

    void MusicView::ensurePCM()
    {
        if (pcmReady)
            return;
        if (!musicProvider)
            return;
        AudioData out;
        if (musicProvider->renderToAudioData(out, 44100, 2) && out.getIsValid())
        {
            pcm = std::move(out);
            pcmReady = true;
        }
    }

    void MusicView::startPlayback()
    {
        if (!audio || !pcmReady)
            return;
        float const* src = pcm.samples;
        Vector<float> temp;
        if (gain != 1.0f)
        {
            temp = pcm.samples;

            for (float& v : temp)
                v *= gain;
            src = temp;
        }

        if (audio->play(src, static_cast<size_t>(pcm.info.numFrames), pcm.info.sampleRate, pcm.info.numChannels))
        {
            playing = true;
        }
    }

    void MusicView::stopPlayback()
    {
        if (audio)
        {
            audio->stop();
        }
        playing = false;
    }
}
