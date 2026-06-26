#include "VideoView.hpp"

#include "Mosaic/Data/ImageDecoder.hpp"
#include "Mosaic/Graphics/ImageConversions.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/ViewService.hpp"

namespace Mosaic
{
    VideoView::VideoView()
        : DocumentView(UI::ViewLayoutFlags::ToolBar | UI::ViewLayoutFlags::StatusBar)
    {
    }

    VideoView::~VideoView()
    {
        finalize();
    }

    bool VideoView::load()
    {
        auto& dataService = getService<Data::DataService>();

        auto decoderOption = dataService.getResourceDecoder(getResourceId());
        if (!decoderOption.hasValue())
        {
            return false;
        }

        Data::Decoder* decoderPtr = decoderOption.getValue();
        if (decoderPtr == nullptr)
        {
            return false;
        }

        TypeId const typeId = decoderPtr->getTypeId();
        if (typeId != MOSAIC_TYPE_ID(Mosaic::Data::Video))
        {
            return false;
        }

        VideoDecoder* videoDecoder = dynamic_cast<VideoDecoder*>(decoderPtr);
        if (videoDecoder == nullptr)
        {
            return false;
        }

        decoder.reset(videoDecoder);

        if (auto const* videoData = static_cast<Data::Video const*>(decoder->getData()))
        {
            info = *videoData;
            loaded = (info.width > 0 && info.height > 0);
            return loaded;
        }

        return false;
    }

    bool VideoView::initialize()
    {
        audio = createPlatformAudioService();
        if (audio != nullptr)
        {
            audioInitialized = audio->initialize();
        }

        playheadSec = 0.0;
        playing = false;
        loop = false;

        // Decode and display the first frame initially
        if (decoder != nullptr)
        {
            decoder->seek(0.0);
            Data::VideoFrame f0;
            if (decoder->readNextVideoFrame(f0))
            {
                playheadSec = f0.ptsSec;
                uploadFrameTexture(f0.image);
                // Seed recent frames buffer
                recentFrames.removeAll();
                recentFrames.pushBack(f0);
            }
        }
        return true;
    }

    void VideoView::finalize()
    {
        destroyFrameTexture();
        if (audio != nullptr)
        {
            audio->finalize();
            audio.reset();
        }
    }

    void VideoView::update()
    {
        auto* viewService = tryGetService<UI::ViewService>();
        float dt = (viewService != nullptr) ? viewService->getDeltaTime() : ImGui::GetIO().DeltaTime;
        updatePlayback(dt);
    }

    void VideoView::renderToolBar()
    {
        float const fullWidth = ImGui::GetContentRegionAvail().x;
        renderPlaybackControls(fullWidth);
    }

    void VideoView::renderPlaybackControls(float width)
    {
        ImVec2 const btn(ImGui::GetFrameHeight() + 6.0f, 0.0f);

        if (ImGui::button("⏮", btn))
        {
            if (audio != nullptr && audio->isPlaying())
            {
                audio->stop();
            }
            decoder->seek(0.0);
            playheadSec = 0.0;
        }

        ImGui::sameLine();

        if (ImGui::button("⬅️", btn))
        {
            if (audio != nullptr && audio->isPlaying())
            {
                audio->stop();
            }
            if (!recentFrames.isEmpty())
            {
                if (recentFrames.getCount() >= 2)
                {
                    recentFrames.popBack();
                    Data::VideoFrame const& prev = recentFrames.back();
                    playheadSec = prev.ptsSec;
                    uploadFrameTexture(prev.image);
                }
            }
            else
            {
                double step = (info.fps > 0.0) ? (1.0 / info.fps) : (1.0 / 30.0);
                double t = std::max(0.0, playheadSec - step);
                if (decoder->seek(t))
                {
                    playheadSec = t;
                    Data::VideoFrame f;

                    if (decoder->readNextVideoFrame(f))
                    {
                        playheadSec = f.ptsSec;
                        uploadFrameTexture(f.image);
                    }
                }
            }
        }

        ImGui::sameLine();

        if (ImGui::button(playing ? "⏸️" : "▶️", ImVec2(0, 0)))
        {
            playing = !playing;
            if (!playing && audio != nullptr && audio->isPlaying())
            {
                audio->stop();
            }
        }

        ImGui::sameLine();

        if (ImGui::button("⏹️", btn))
        {
            playing = false;
            if (audio != nullptr && audio->isPlaying())
            {
                audio->stop();
            }
            decoder->seek(0.0);
            playheadSec = 0.0;
            Data::VideoFrame f0;
            if (decoder->readNextVideoFrame(f0))
            {
                playheadSec = f0.ptsSec;
                uploadFrameTexture(f0.image);
            }
        }

        ImGui::sameLine();

        if (ImGui::button("➡️", btn))
        {
            if (audio != nullptr && audio->isPlaying())
            {
                audio->stop();
            }
            double step = (info.fps > 0.0) ? (1.0 / info.fps) : (1.0 / 30.0);
            double t = playheadSec + step;
            if (decoder->seek(t))
            {
                playheadSec = t;
                Data::VideoFrame f;
                if (decoder->readNextVideoFrame(f))
                {
                    playheadSec = f.ptsSec;
                    uploadFrameTexture(f.image);
                }
            }
        }

        ImGui::sameLine();

        if (ImGui::button("⏭", btn))
        {
            if (audio != nullptr && audio->isPlaying())
            {
                audio->stop();
            }
            double end = info.durationSec > 0.0 ? info.durationSec : playheadSec;
            decoder->seek(end);
            playheadSec = end;
        }

        ImGui::sameLine();
        ImGui::checkbox("Loop", &loop);

        // Timeline
        ImGui::sameLine();

        float const sliderWidth = std::max(150.0f, width * 0.35f);
        ImGui::SetNextItemWidth(sliderWidth);
        double minT = 0.0;
        double maxT = info.durationSec > 0.0 ? info.durationSec : std::max(60.0, playheadSec + 1.0);
        if (ImGui::SliderScalar("##timeline", ImGuiDataType_Double, &playheadSec, &minT, &maxT, " "))
        {
            if (audio != nullptr && audio->isPlaying())
            {
                audio->stop();
            }
            decoder->seek(playheadSec);
        }

        // Volume
        ImGui::sameLine();

        if (ImGui::button(muted ? "Unmute" : "Mute"))
        {
            muted = !muted;
            if (audio != nullptr)
            {
                audio->setMuted(muted);
            }
        }

        ImGui::sameLine();

        ImGui::SetNextItemWidth(120.0f);
        float volPercent = volume * 100.0f;
        if (ImGui::SliderFloat("##volume", &volPercent, 0.0f, 100.0f, "Vol %.0f%%", ImGuiSliderFlags_NoInput))
        {
            if (volPercent < 0.5f)
            {
                volPercent = 0.0f;
            }

            if (volPercent > 99.5f)
            {
                volPercent = 100.0f;
            }

            volume = volPercent / 100.0f;
            if (audio != nullptr)
            {
                audio->setVolume(volume);
            }
        }
    }

    void VideoView::renderContent()
    {
        ImVec2 const avail = ImGui::getContentSize();
        if (frameTextureId != 0)
        {
            ImGui::image(static_cast<ImTextureID>(static_cast<uintptr_t>(frameTextureId)), avail);
        }
        else
        {
            ImGui::dummy(avail);
        }
    }

    void VideoView::renderStatusBar()
    {
        String left = "";
        if (info.width > 0 && info.height > 0)
        {
            left = StringUtilities::toString(info.width) + "x" + StringUtilities::toString(info.height);
        }

        String right = (info.fps > 0.0 ? StringUtilities::toString(static_cast<int>(std::lround(info.fps))) + " fps" : String());
        ImGui::text(left);
        ImGui::sameLine();

        ImGui::text("    ");
        ImGui::sameLine();

        String timeStr = (info.durationSec > 0.0 ? (StringUtilities::toString(static_cast<int>(playheadSec)) + "/" + StringUtilities::toString(static_cast<int>(info.durationSec)) + " s") : String());
        ImGui::text(timeStr);

        if (info.hasAudio)
        {
            ImGui::sameLine();
            ImGui::text("    ");
            ImGui::sameLine();

            String audioInfo = StringUtilities::toString(info.audioSampleRate / 1000) + " kHz";
            if (info.audioChannels == 1)
            {
                audioInfo += " Mono";
            }
            else if (info.audioChannels == 2)
            {
                audioInfo += " Stereo";
            }
            else if (info.audioChannels > 2)
            {
                audioInfo += " " + StringUtilities::toString(info.audioChannels) + "ch";
            }
            ImGui::text(audioInfo);
        }

        ImGui::sameLine();
        ImGui::text("    ");
        ImGui::sameLine();
        ImGui::text(right);
    }

    void VideoView::updatePlayback([[maybe_unused]] float dt)
    {
        if (!playing || decoder == nullptr)
        {
            return;
        }

        Data::VideoFrame vf;
        if (decoder->readNextVideoFrame(vf))
        {
            playheadSec = vf.ptsSec;
            recentFrames.pushBack(vf);
            if (recentFrames.getCount() > recentFramesMax)
            {
                recentFrames.popFront();
            }
            uploadFrameTexture(vf.image);
        }
        else if (info.durationSec > 0.0 && playheadSec >= info.durationSec)
        {
            if (loop)
            {
                decoder->seek(0.0);
                playheadSec = 0.0;
                if (audio != nullptr && audio->isPlaying())
                {
                    audio->stop();
                }
            }
            else
            {
                playing = false;
                if (audio != nullptr && audio->isPlaying())
                {
                    audio->stop();
                }
            }
        }

        if (audio != nullptr && audioInitialized && info.hasAudio)
        {
            Data::AudioChunk chunk;
            if (decoder->readNextAudioChunk(chunk, 2048))
            {
                size_t frames = static_cast<size_t>(chunk.samples.getCount()) / static_cast<size_t>(chunk.numChannels);
                if (frames > 0)
                {
                    if (!audio->isPlaying())
                    {
                        audio->play(chunk.samples.asPointer(), frames, chunk.sampleRate, chunk.numChannels);
                    }
                    else
                    {
                        audio->queue(chunk.samples.asPointer(), frames, chunk.sampleRate, chunk.numChannels);
                    }
                }
            }
        }
    }

    void VideoView::uploadFrameTexture(Data::Image const& imageBuffer)
    {
        if (imageBuffer.frames.isEmpty())
        {
            return;
        }
        Data::ImageBuffer const& frame = imageBuffer.frames.front().image;
        if (frame.width <= 0 || frame.height <= 0)
        {
            return;
        }
        if (frameTextureId == 0)
        {
            glGenTextures(1, &frameTextureId);
            glBindTexture(GL_TEXTURE_2D, frameTextureId);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        }
        else
        {
            glBindTexture(GL_TEXTURE_2D, frameTextureId);
        }
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        
        auto& dataService = getService<Data::DataService>();
        auto decoderOption = dataService.getResourceDecoder(getResourceId());
        if (decoderOption.hasValue())
        {
            ImageDecoder* imageDecoder = dynamic_cast<ImageDecoder*>(decoderOption.getValue());
            if (imageDecoder != nullptr)
            {
                auto frameBufferResult = imageDecoder->getFrameBuffer(0);
                if (!frameBufferResult.isError())
                {
                    auto const& fb = frameBufferResult.getValue();
                    if (fb.format == Data::PixelFormat::RGBA8 && fb.data != nullptr)
                    {
                        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, frame.width, frame.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, fb.data);
                    }
                    else if (fb.data != nullptr)
                    {
                        Vector<uint8> rgba = Graphics::ImageConversions::convertPixelFormat(
                            fb.data, fb.stride, frame.width, frame.height, fb.format, Data::PixelFormat::RGBA8);
                        if (!rgba.isEmpty())
                        {
                            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, frame.width, frame.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.asPointer());
                        }
                    }
                }
            }
        }
    }

    void VideoView::destroyFrameTexture()
    {
        if (frameTextureId != 0)
        {
            glDeleteTextures(1, &frameTextureId);
            frameTextureId = 0;
        }
    }
}
