#include "AudioPreviewPanel.hpp"

#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Data/AudioDecoder.hpp"
#include "Mosaic/Data/Decoder.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/UI/ColorConversion.hpp"

namespace Mosaic::UI
{
    AudioPreviewPanel::~AudioPreviewPanel()
    {
        stopPlayback();

        if (audioService != nullptr)
        {
            audioService->finalize();
            audioService.reset();
        }

        ExtensionSettings::set<float>("ui/audioPreviewVolume", volume);
    }

    bool AudioPreviewPanel::load(Data::DataHandle const& handle)
    {
        stopPlayback();

        waveformData.removeAll();
        audio = nullptr;
        audioDecoder = nullptr;
        decoder = nullptr;
        dataLoaded = false;

        float const defaultVolume = 1.0f;
        float storedVolume = ExtensionSettings::get<float>("ui/audioPreviewVolume");
        volume = (storedVolume > 0.0f) ? storedVolume : defaultVolume;

        if (handle.getType().typeId == MOSAIC_TYPE_ID(Data::Audio))
        {
            decoder = handle.getDecoder();
            audioDecoder = dynamic_cast<AudioDecoder*>(decoder.get());

            if (audioDecoder != nullptr)
            {
                audio = audioDecoder->getAudio();
                if (audio != nullptr && audio->getIsValid())
                {
                    generateWaveformData();
                    dataLoaded = true;

                    bool const autoPlay = ExtensionSettings::get<bool>("autoPlayInPreview");
                    if (autoPlay)
                    {
                        shouldAutoPlay = true;
                    }

                    return true;
                }
            }
        }

        return false;
    }

    void AudioPreviewPanel::render(ImVec2 avail, UI::PreviewRenderMode renderMode, UI::PreviewBackgroundMode backgroundMode)
    {
        if (audio == nullptr || !dataLoaded)
        {
            ImGui::text("No audio");
            return;
        }

        if (shouldAutoPlay && !isPlaying && !isPaused)
        {
            startPlayback();
            shouldAutoPlay = false;
        }

        updatePlaybackState();

        bool const isThumb = (renderMode == UI::PreviewRenderMode::Thumbnail) || (renderMode == UI::PreviewRenderMode::ThumbnailLive);
        float const boxW = isThumb ? std::max(1.0f, std::min(avail.x, avail.y)) : std::max(1.0f, avail.x);
        float const boxH = isThumb ? std::max(1.0f, std::min(avail.x, avail.y)) : std::max(1.0f, avail.y);

        ImDrawList* draw = ImGui::GetWindowDrawList();
        ImVec2 const pos = ImGui::GetCursorScreenPos();
        ImVec2 const bgMin = pos;
        ImVec2 const bgMax = ImVec2(pos.x + boxW, pos.y + boxH);

        draw->PushClipRect(bgMin, bgMax, true);

        if (backgroundMode == UI::PreviewBackgroundMode::Filled ||
            backgroundMode == UI::PreviewBackgroundMode::Checkered ||
            backgroundMode == UI::PreviewBackgroundMode::Slashed)
        {
            draw->AddRectFilled(bgMin, bgMax, IM_COL32(235, 235, 235, 255));
        }

        draw->PopClipRect();

        drawWaveform(pos, ImVec2(boxW, boxH));

        ImGui::setCursorScreenPos(pos);
        ImGui::dummy(ImVec2(boxW, boxH));

        if (renderMode == UI::PreviewRenderMode::Preview)
        {
            ImVec2 const mouse = ImGui::GetIO().MousePos;
            bool const hovered = mouse.x >= pos.x && mouse.x <= bgMax.x && mouse.y >= pos.y && mouse.y <= bgMax.y;

            renderPlaybackControls(pos, ImVec2(boxW, boxH), hovered);
        }
    }

    void AudioPreviewPanel::generateWaveformData()
    {
        if (audioDecoder == nullptr || audio == nullptr || !audio->getIsValid())
        {
            return;
        }

        constexpr size_t maxPoints = 2048;
        int64 const frameCount = audio->frameCount;
        int32 const channelCount = audio->channelCount;

        if (frameCount <= 0 || channelCount <= 0)
        {
            return;
        }

        auto framesResult = audioDecoder->decodeFrames(0, frameCount);
        if (framesResult.isError())
        {
            MOSAIC_LOG_ERROR("AudioPreview", "Failed to decode audio frames");
            return;
        }

        Vector<float> const& samples = framesResult.getValue().samples;

        if (samples.isEmpty())
        {
            return;
        }

        Vector<float> mono;
        mono.resize(static_cast<size_t>(frameCount));

        for (int64 i = 0; i < frameCount; ++i)
        {
            double acc = 0.0;
            for (int32 c = 0; c < channelCount; ++c)
            {
                acc += samples[static_cast<size_t>(i * static_cast<int64>(channelCount) + c)];
            }
            mono[static_cast<size_t>(i)] = static_cast<float>(acc / channelCount);
        }

        size_t const targetPoints = std::min(maxPoints, static_cast<size_t>(frameCount));
        waveformData.resize(targetPoints);

        for (size_t i = 0; i < targetPoints; ++i)
        {
            int64 const frame = static_cast<int64>((i * static_cast<uint64>(frameCount)) / targetPoints);
            waveformData[i] = mono[static_cast<size_t>(frame)];
        }
    }

    void AudioPreviewPanel::drawWaveform(ImVec2 const& pos, ImVec2 const& size)
    {
        if (waveformData.isEmpty())
        {
            return;
        }

        ImDrawList* draw = ImGui::GetWindowDrawList();

        Mosaic::Color waveColor = ExtensionSettings::get<Mosaic::Color>("ui/audioWaveformColor");
        ImU32 const col = ImGui::ColorConvertFloat4ToU32(UI::toImVec4(waveColor));

        float const midY = pos.y + size.y * 0.5f;
        float const amp = size.y * 0.45f;
        size_t const count = waveformData.getCount();

        if (count < 2)
        {
            return;
        }

        for (size_t i = 0; i < count - 1; ++i)
        {
            float const x0 = pos.x + (static_cast<float>(i) / static_cast<float>(count - 1)) * size.x;
            float const x1 = pos.x + (static_cast<float>(i + 1) / static_cast<float>(count - 1)) * size.x;
            float const y0 = midY - waveformData[i] * amp;
            float const y1 = midY - waveformData[i + 1] * amp;

            draw->AddLine(ImVec2(x0, y0), ImVec2(x1, y1), col, 1.5f);
        }

        draw->AddLine(ImVec2(pos.x, midY), ImVec2(pos.x + size.x, midY), IM_COL32(80, 80, 80, 180), 1.0f);
    }

    void AudioPreviewPanel::updatePlaybackState()
    {
        if (isPlaying && !isPaused && audioService != nullptr && !audioService->isPlaying())
        {
            isPlaying = false;
            isPaused = false;
        }
    }

    void AudioPreviewPanel::renderPlaybackControls(ImVec2 const& pos, ImVec2 const& size, bool hovered)
    {
        if (!hovered && !showVolumeSlider)
        {
            return;
        }

        float const toolbarHeight = 32.0f;
        float const buttonSize = 28.0f;
        float const buttonSpacing = 4.0f;
        float const toolbarWidth = buttonSize * 3 + buttonSpacing * 2;

        ImVec2 const toolbarPos = ImVec2(
            pos.x + (size.x - toolbarWidth) * 0.5f,
            pos.y + size.y - toolbarHeight - 4.0f);

        if (hovered)
        {
            ImGui::setCursorScreenPos(toolbarPos);

            ImGui::pushStyleColor(ImGui::Color::Button, ImVec4(0.15f, 0.15f, 0.15f, 0.85f));
            ImGui::pushStyleColor(ImGui::Color::ButtonHovered, ImVec4(0.25f, 0.25f, 0.25f, 0.95f));
            ImGui::pushStyleColor(ImGui::Color::ButtonActive, ImVec4(0.35f, 0.35f, 0.35f, 1.0f));
            ImGui::pushStyleVar(ImGui::StyleVar::FrameRounding, 4.0f);
            ImGui::pushStyleVar(ImGui::StyleVar::ItemSpacing, ImVec2(buttonSpacing, 0));

            String const playPauseIcon = isPlaying ? "⏸" : "▶";
            if (ImGui::button(playPauseIcon.asPointer(), ImVec2(buttonSize, buttonSize)))
            {
                togglePlayPause();
            }

            if (ImGui::isItemHovered())
            {
                ImGui::setTooltip(isPlaying ? "Pause" : "Play");
            }

            ImGui::sameLine();

            if (ImGui::button("⏹", ImVec2(buttonSize, buttonSize)))
            {
                stopPlayback();
            }

            if (ImGui::isItemHovered())
            {
                ImGui::setTooltip("Stop");
            }

            ImGui::sameLine();

            String const volumeIcon = volume < 0.01f ? "🔇" : (volume > 0.5f ? "🔊" : "🔉");
            if (ImGui::button(volumeIcon.asPointer(), ImVec2(buttonSize, buttonSize)))
            {
                showVolumeSlider = !showVolumeSlider;
            }

            if (ImGui::isItemHovered())
            {
                ImGui::setTooltip("Volume");
            }

            ImGui::popStyleVar(2);
            ImGui::popStyleColor(3);
        }

        if (showVolumeSlider)
        {
            float const sliderWidth = 8.0f;
            float const sliderHeight = 100.0f;
            float const sliderPadding = 4.0f;
            float const windowWidth = sliderWidth + sliderPadding * 2.0f;
            float const windowHeight = sliderHeight + sliderPadding * 2.0f;

            ImVec2 const sliderPos = ImVec2(
                toolbarPos.x + buttonSize * 2 + buttonSpacing * 2 + (buttonSize - windowWidth) * 0.5f,
                toolbarPos.y - windowHeight - 4.0f);

            ImGui::SetNextWindowPos(sliderPos, ImGuiCond_Always);
            ImGui::SetNextWindowSize(ImVec2(windowWidth, windowHeight), ImGuiCond_Always);

            ImGui::pushStyleColor(ImGui::Color::WindowBg, ImVec4(0.15f, 0.15f, 0.15f, 0.95f));
            ImGui::pushStyleColor(ImGui::Color::Border, ImVec4(0.4f, 0.4f, 0.4f, 1.0f));
            ImGui::pushStyleColor(ImGui::Color::SliderGrab, ImVec4(0.95f, 0.95f, 0.95f, 1.0f));
            ImGui::pushStyleColor(ImGui::Color::SliderGrabActive, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
            ImGui::pushStyleColor(ImGui::Color::FrameBg, ImVec4(0.25f, 0.25f, 0.25f, 1.0f));
            ImGui::pushStyleColor(ImGui::Color::FrameBgHovered, ImVec4(0.3f, 0.3f, 0.3f, 1.0f));
            ImGui::pushStyleColor(ImGui::Color::FrameBgActive, ImVec4(0.35f, 0.35f, 0.35f, 1.0f));

            ImGui::pushStyleVar(ImGui::StyleVar::WindowPadding, ImVec2(sliderPadding, sliderPadding));
            ImGui::pushStyleVar(ImGui::StyleVar::WindowRounding, 8.0f);
            ImGui::pushStyleVar(ImGui::StyleVar::FramePadding, ImVec2(0.0f, 0.0f));
            ImGui::pushStyleVar(ImGui::StyleVar::FrameRounding, 4.0f);
            ImGui::pushStyleVar(ImGui::StyleVar::GrabRounding, 12.0f);
            ImGui::pushStyleVar(ImGui::StyleVar::GrabMinSize, 14.0f);

            ImGui::Begin("##VolumeSlider", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar);

            if (ImGui::VSliderFloat("##vol", ImVec2(sliderWidth, sliderHeight), &volume, 0.0f, 1.0f, ""))
            {
                if (audioService != nullptr)
                {
                    audioService->setVolume(volume);
                }
                ExtensionSettings::set<float>("ui/audioPreviewVolume", volume);
            }

            if (ImGui::IsItemHovered())
            {
                char buf[32];
                snprintf(buf, sizeof(buf), "%d%%", static_cast<int>(volume * 100.0f));
                ImGui::SetTooltip("%s", buf);
            }

            bool const sliderActive = ImGui::IsItemActive();
            bool const windowHovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_RootAndChildWindows);
            bool const clickedOutside = ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !windowHovered && !sliderActive;

            if (clickedOutside)
            {
                showVolumeSlider = false;
            }

            ImGui::End();

            ImGui::popStyleVar(6);
            ImGui::popStyleColor(7);
        }
    }

    void AudioPreviewPanel::startPlayback()
    {
        if (audioDecoder == nullptr || audio == nullptr || !audio->getIsValid())
        {
            return;
        }

        if (audioService == nullptr)
        {
            audioService = createPlatformAudioService();
            if (audioService == nullptr)
            {
                MOSAIC_LOG_ERROR("AudioPreview", "Failed to create audio service");
                return;
            }

            if (!audioService->initialize())
            {
                MOSAIC_LOG_ERROR("AudioPreview", "Failed to initialize audio service");
                audioService.reset();
                return;
            }
        }

        auto framesResult = audioDecoder->decodeFrames(0, audio->frameCount);
        if (framesResult.isError())
        {
            MOSAIC_LOG_ERROR("AudioPreview", "Failed to decode audio frames for playback");
            return;
        }

        Data::AudioBuffer const& buffer = framesResult.getValue();

        audioService->setVolume(volume);

        size_t const numFrames = static_cast<size_t>(audio->frameCount);
        if (audioService->play(buffer.samples.asPointer(), numFrames, audio->sampleRate, audio->channelCount))
        {
            isPlaying = true;
            isPaused = false;
            playbackStartTime = ImGui::GetTime();
            pausedPosition = 0.0;
        }
        else
        {
            MOSAIC_LOG_ERROR("AudioPreview", "Failed to start audio playback");
        }
    }

    void AudioPreviewPanel::pausePlayback()
    {
        if (!isPlaying || isPaused)
        {
            return;
        }

        if (audioService != nullptr)
        {
            double currentTime = ImGui::GetTime();
            pausedPosition = currentTime - playbackStartTime;
            audioService->stop();
        }

        isPlaying = false;
        isPaused = true;
    }

    void AudioPreviewPanel::resumePlayback()
    {
        if (!isPaused)
        {
            return;
        }

        if (audioDecoder == nullptr || audio == nullptr || !audio->getIsValid())
        {
            return;
        }

        auto framesResult = audioDecoder->decodeFrames(0, audio->frameCount);
        if (framesResult.isError())
        {
            MOSAIC_LOG_ERROR("AudioPreview", "Failed to decode audio frames for resume");
            return;
        }

        Data::AudioBuffer const& buffer = framesResult.getValue();

        int64 const startFrame = static_cast<int64>(pausedPosition * audio->sampleRate);
        if (startFrame >= audio->frameCount)
        {
            stopPlayback();
            return;
        }

        size_t const offsetSamples = static_cast<size_t>(startFrame * audio->channelCount);
        size_t const remainingFrames = static_cast<size_t>(audio->frameCount - startFrame);

        if (audioService != nullptr)
        {
            audioService->setVolume(volume);

            if (audioService->play(buffer.samples.asPointer() + offsetSamples, remainingFrames, audio->sampleRate, audio->channelCount))
            {
                isPlaying = true;
                isPaused = false;
                playbackStartTime = ImGui::GetTime() - pausedPosition;
            }
            else
            {
                MOSAIC_LOG_ERROR("AudioPreview", "Failed to resume audio playback");
            }
        }
    }

    void AudioPreviewPanel::stopPlayback()
    {
        if (audioService != nullptr)
        {
            audioService->stop();
        }

        isPlaying = false;
        isPaused = false;
        pausedPosition = 0.0;
        playbackStartTime = 0.0;
    }

    void AudioPreviewPanel::togglePlayPause()
    {
        if (isPlaying)
        {
            pausePlayback();
        }
        else if (isPaused)
        {
            resumePlayback();
        }
        else
        {
            startPlayback();
        }
    }
}
