#include "AudioView.hpp"

#include "Mosaic/Core/Color.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Data/AudioDecoder.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/Services/ViewSettingsService.hpp"
#include "Mosaic/UI/ColorConversion.hpp"
#include "Mosaic/UI/Utilities.hpp"

#include <complex>

namespace Mosaic
{
    AudioView::AudioView()
        : DocumentView(UI::ViewLayoutFlags::ToolBar | UI::ViewLayoutFlags::StatusBar)
    {
    }

    AudioView::~AudioView()
    {
        finalize();
    }

    bool AudioView::initialize()
    {
        registerLocalPanel(UI::LocalPanelDefinition{
            .id = "waveform",
            .title = "Waveform",
            .icon = "〰️",
            .preferredDock = UI::DockPosition::Center,
            .togglable = false,
            .visibleByDefault = true,
            .renderer = [this]()
            {
                renderWaveformPanel();
            },
        });

        registerLocalPanel(UI::LocalPanelDefinition{
            .id = "info",
            .title = "Info",
            .icon = "ℹ️",
            .preferredDock = UI::DockPosition::Right,
            .togglable = true,
            .visibleByDefault = true,
            .renderer = [this]()
            {
                renderInfoPanel();
            },
        });

        registerLocalPanel(UI::LocalPanelDefinition{
            .id = "analyzer",
            .title = "Spectrum Analyzer",
            .icon = "📊",
            .preferredDock = UI::DockPosition::Bottom,
            .togglable = true,
            .visibleByDefault = true,
            .renderer = [this]()
            {
                renderAnalyzerPanel();
            },
        });

        registerLocalPanel(UI::LocalPanelDefinition{
            .id = "spectrogram",
            .title = "Spectrogram",
            .icon = "🎨",
            .preferredDock = UI::DockPosition::Bottom,
            .togglable = true,
            .visibleByDefault = true,
            .renderer = [this]()
            {
                renderSpectrogramPanel();
            },
        });

        registerLocalPanel(UI::LocalPanelDefinition{
            .id = "levels",
            .title = "Levels",
            .icon = "📈",
            .preferredDock = UI::DockPosition::Bottom,
            .togglable = true,
            .visibleByDefault = true,
            .renderer = [this]()
            {
                renderLevelsPanel();
            },
        });

        audioService = createPlatformAudioService();
        if (audioService == nullptr)
        {
            return false;
        }

        if (!audioService->initialize())
        {
            audioService.reset();
            return false;
        }

        SettingsService* settingsService = Mosaic::getService<ViewSettingsService>().getStore();
        UI::ViewSettings viewSettings(settingsService, String("ui/views/") + getId() + "/");
        registerViewSettings(viewSettings);
        loadViewState(viewSettings);

        return true;
    }

    bool AudioView::load()
    {
        auto& dataService = getService<Data::DataService>();

        auto decoderOption = dataService.getResourceDecoder(getResourceId());
        if (!decoderOption.hasValue())
        {
            return false;
        }

        decoder = dynamic_cast<AudioDecoder*>(decoderOption.getValue());
        if (decoder == nullptr)
        {
            return false;
        }

        auto const* audioData = decoder->getAudio();
        if (audioData == nullptr || !audioData->getIsValid())
        {
            return false;
        }

        audio = *audioData;

        if (audio.frameCount <= 0)
        {
            MOSAIC_LOG_ERROR("AudioView", "Audio has zero or negative frame count: {}", audio.frameCount);
            return false;
        }

        auto framesResult = decoder->decodeFrames(0, audio.frameCount);
        if (framesResult.isError())
        {
            MOSAIC_LOG_ERROR("AudioView", "Failed to decode {} frames (error code: {})", audio.frameCount, static_cast<int>(framesResult.getError()));
            return false;
        }

        cachedSamples = std::move(framesResult.getValue().samples);
        
        if (cachedSamples.isEmpty())
        {
            MOSAIC_LOG_ERROR("AudioView", "decodeFrames returned empty samples for {} frames, channels: {}", audio.frameCount, audio.channelCount);
            return false;
        }
        
        MOSAIC_LOG_DEBUG("AudioView", "Successfully loaded {} samples from {} frames", cachedSamples.getCount(), audio.frameCount);
        
        loaded = audio.getIsValid() && !cachedSamples.isEmpty();

        // Load persisted visibility and view mode
        infoVisible = ExtensionSettings::get<bool>("ui/showAudioInfoPanel");
        String vm = ExtensionSettings::get<String>("ui/audioViewMode");

        if (vm == "Waveform")
        {
            viewMode = 0;
        }
        else if (vm == "dB")
        {
            viewMode = 1;
        }
        else if (vm == "Both")
        {
            viewMode = 2;
        }

        ensureWaveform();
        return loaded;
    }

    void AudioView::finalize()
    {
        SettingsService* settingsService = Mosaic::getService<ViewSettingsService>().getStore();
        UI::ViewSettings viewSettings(settingsService, String("ui/views/") + getId() + "/");
        saveViewState(viewSettings);

        stopPlayback();

        if (audioService != nullptr)
        {
            audioService->finalize();
            audioService.reset();
        }
    }

    void AudioView::onKeyPressed(int key, [[maybe_unused]] int mods)
    {
        if (key == GLFW_KEY_SPACE)
        {
            if (playing)
            {
                if (loaded)
                {
                    double sec = audioService->getPlaybackPositionSeconds();
                    Data::Audio const& info = audio;

                    if (info.sampleRate > 0)
                    {
                        double elapsed = (sec > 0.0 ? sec : uiPlaySeconds);
                        int64 frames = static_cast<int64>(elapsed * static_cast<double>(info.sampleRate));
                        int64 total = numFrames;
                        int64 newOffset = startFrameOffset + frames;

                        if (loop && total > 0)
                        {
                            newOffset = newOffset % total;
                        }

                        if (total > 0 && newOffset >= total)
                        {
                            newOffset = total - 1;
                        }

                        if (newOffset < 0)
                        {
                            newOffset = 0;
                        }

                        pausedFrameOffset = newOffset;
                    }
                }

                pausePlayback();
            }
            else
            {
                startPlayback();
            }
        }
        else if (key == GLFW_KEY_S)
        {
            stopPlayback();
        }
    }

    void AudioView::update()
    {
        // UI playback timer and backend sync
        if (playing)
        {
            uiPlaySeconds += ImGui::GetIO().DeltaTime * std::max(0.001f, playbackRate);

            if (audioService != nullptr && !audioService->isPlaying())
            {
                if (loop)
                {
                    pausedFrameOffset = 0;
                    startFrameOffset = 0;
                    uiPlaySeconds = 0.0;
                    startPlayback();
                }
                else
                {
                    playing = false;
                }
            }

            Data::Audio const& info = audio;
            double dur = info.getDurationSeconds();
            if (dur > 0.0)
            {
                double tSec = 0.0;
                if (audioService && audioService->isPlaying())
                {
                    double backend = audioService->getPlaybackPositionSeconds();
                    double elapsed = (backend > 0.0 ? backend * static_cast<double>(std::max(0.001f, playbackRate)) : uiPlaySeconds);
                    tSec = elapsed + static_cast<double>(startFrameOffset) / static_cast<double>(std::max(1, info.sampleRate));
                }
                else
                {
                    tSec = uiPlaySeconds + static_cast<double>(startFrameOffset) / static_cast<double>(std::max(1, info.sampleRate));
                }

                if (loop && tSec > dur)
                {
                    tSec = fmod(tSec, dur);
                }

                float playheadRatio = static_cast<float>(std::clamp(tSec / dur, 0.0, 1.0));
                float viewWidth = 1.0f / std::max(1.0f, zoom);
                
                if (viewWidth < 1.0f)
                {
                    float windowStart = scroll * (1.0f - viewWidth);
                    float windowEnd = windowStart + viewWidth;

                    if (playheadRatio < windowStart || playheadRatio > windowEnd)
                    {
                        float newWindowStart = std::clamp(playheadRatio - viewWidth * 0.5f, 0.0f, 1.0f - viewWidth);
                        scroll = newWindowStart / std::max(1e-6f, (1.0f - viewWidth));
                        scroll = std::clamp(scroll, 0.0f, 1.0f);
                    }
                }
            }

            ensureAnalyzer();
            updateAnalyzerSpectrum(ImGui::GetIO().DeltaTime);

            ensureSpectrogram();
            updateSpectrogram(ImGui::GetIO().DeltaTime);

            updateLevels(ImGui::GetIO().DeltaTime);
        }
    }

    void AudioView::renderToolBar()
    {
        if (!loaded)
        {
            ImGui::text("No audio loaded");
            return;
        }

        if (ImGui::button(playing ? "⏸" : "▶"))
        {
            if (playing)
            {
                if (audioService)
                {
                    double sec = audioService->getPlaybackPositionSeconds();
                    Data::Audio const& info = audio;

                    if (info.sampleRate > 0)
                    {
                        double elapsed = (sec > 0.0 ? sec * static_cast<double>(std::max(0.001f, playbackRate)) : uiPlaySeconds);
                        int64 frames = static_cast<int64>(elapsed * static_cast<double>(info.sampleRate));
                        int64 total = numFrames;
                        int64 newOffset = startFrameOffset + frames;

                        if (loop && total > 0)
                        {
                            newOffset = newOffset % total;
                        }

                        if (total > 0 && newOffset >= total)
                        {
                            newOffset = total - 1;
                        }

                        if (newOffset < 0)
                        {
                            newOffset = 0;
                        }

                        pausedFrameOffset = newOffset;
                    }
                }

                pausePlayback();
            }
            else
            {
                startPlayback();
            }
        }
        if (ImGui::isItemHovered())
        {
            ImGui::setTooltip(playing ? "Pause" : "Play");
        }

        ImGui::sameLine();
        if (ImGui::button("⏹"))
        {
            stopPlayback();
            pausedFrameOffset = 0;
            startFrameOffset = 0;
            uiPlaySeconds = 0.0;
        }
        if (ImGui::isItemHovered())
        {
            ImGui::setTooltip("Stop");
        }

        ImGui::sameLine();
        ImGui::SeparatorEx(ImGuiSeparatorFlags_Vertical);

        ImGui::sameLine();
        UI::togglePushButton("🔁", &loop);
        if (ImGui::isItemHovered())
        {
            ImGui::setTooltip(loop ? "Disable repeat" : "Enable repeat");
        }

        ImGui::sameLine();
        ImGui::SeparatorEx(ImGuiSeparatorFlags_Vertical);

        ImGui::sameLine();
        ImGui::text("Zoom");

        auto adjustZoom = [&](float newZoom, float pivot)
        {
            float oldZoom = zoom;
            newZoom = std::clamp(newZoom, 0.25f, 32.0f);

            float view = 1.0f / newZoom;
            float oldView = 1.0f / oldZoom;
            float start = scroll * (1.0f - oldView);
            float newStart = start + pivot * (oldView - view);

            zoom = newZoom;
            scroll = std::clamp(newStart / std::max(1e-6f, (1.0f - view)), 0.0f, 1.0f);
        };

        ImGui::sameLine();
        if (ImGui::button("-##ZoomOut"))
        {
            adjustZoom(zoom / 1.25f, 0.5f);
        }
        if (ImGui::isItemHovered())
        {
            ImGui::setTooltip("Zoom out");
        }

        ImGui::sameLine();
        ImGui::setNextItemWidth(120.0f);
        ImGui::SliderFloat("##zoom", &zoom, 0.25f, 16.0f, "%.2fx");

        ImGui::sameLine();
        if (ImGui::button("+##ZoomIn"))
        {
            adjustZoom(zoom * 1.25f, 0.5f);
        }
        if (ImGui::isItemHovered())
        {
            ImGui::setTooltip("Zoom in");
        }

        ImGui::sameLine();
        if (ImGui::button("Reset##ZoomReset"))
        {
            zoom = 1.0f;
            scroll = 0.0f;
        }
        if (ImGui::isItemHovered())
        {
            ImGui::setTooltip("Reset zoom");
        }

        ImGui::sameLine();
        ImGui::SeparatorEx(ImGuiSeparatorFlags_Vertical);

        ImGui::sameLine();
        if (ImGui::button("👁 View"))
        {
            ImGui::openPopup("AudioViewMenu");
        }

        if (ImGui::beginPopup("AudioViewMenu"))
        {
            if (ImGui::menuItem("Info panel", nullptr, &infoVisible))
            {
                ExtensionSettings::set<bool>("ui/showAudioInfoPanel", infoVisible);
            }

            ImGui::separator();

            if (ImGui::menuItem("Waveform", nullptr, viewMode == 0))
            {
                viewMode = 0;
                ExtensionSettings::set<String>("ui/audioViewMode", "Waveform");
            }

            if (ImGui::menuItem("dB (magnitude)", nullptr, viewMode == 1))
            {
                viewMode = 1;
                ExtensionSettings::set<String>("ui/audioViewMode", "dB");
            }

            if (ImGui::menuItem("Both", nullptr, viewMode == 2))
            {
                viewMode = 2;
                ExtensionSettings::set<String>("ui/audioViewMode", "Both");
            }

            ImGui::endPopup();
        }

        ImGui::sameLine();
        if (ImGui::button("⚙ Settings"))
        {
            ImGui::openPopup("AudioSettingsMenu");
        }

        if (ImGui::beginPopup("AudioSettingsMenu"))
        {
            if (ImGui::menuItem("Mute left", nullptr, muteLeft))
            {
                muteLeft = !muteLeft;
                if (audioService)
                {
                    audioService->setChannelMute(muteLeft, muteRight);
                    if (playing)
                    {
                        double sec = audioService->getPlaybackPositionSeconds();
                        Data::Audio const& info = audio;

                        if (info.sampleRate > 0)
                        {
                            double elapsed = (sec > 0.0 ? sec * static_cast<double>(std::max(0.001f, playbackRate)) : uiPlaySeconds);
                            int64 frames = static_cast<int64>(elapsed * static_cast<double>(info.sampleRate));
                            int64 total = numFrames;
                            int64 newOffset = startFrameOffset + frames;

                            if (total > 0 && newOffset >= total)
                            {
                                newOffset = total - 1;
                            }

                            if (newOffset < 0)
                            {
                                newOffset = 0;
                            }

                            pausedFrameOffset = newOffset;
                        }

                        startPlayback();
                    }
                }
            }

            if (ImGui::menuItem("Mute right", nullptr, muteRight))
            {
                muteRight = !muteRight;
                if (audioService)
                {
                    audioService->setChannelMute(muteLeft, muteRight);
                    if (playing)
                    {
                        double sec = audioService->getPlaybackPositionSeconds();
                        Data::Audio const& info = audio;

                        if (info.sampleRate > 0)
                        {
                            double elapsed = (sec > 0.0 ? sec * static_cast<double>(std::max(0.001f, playbackRate)) : uiPlaySeconds);
                            int64 frames = static_cast<int64>(elapsed * static_cast<double>(info.sampleRate));
                            int64 total = numFrames;
                            int64 newOffset = startFrameOffset + frames;

                            if (total > 0 && newOffset >= total)
                            {
                                newOffset = total - 1;
                            }

                            if (newOffset < 0)
                            {
                                newOffset = 0;
                            }

                            pausedFrameOffset = newOffset;
                        }

                        startPlayback();
                    }
                }
            }

            ImGui::endPopup();
        }
    }

    void AudioView::renderContent()
    {
        if (!loaded)
        {
            return;
        }

        ensureWaveform();
        renderLocalDockspaceAndPanels();
    }

    void AudioView::renderStatusBar()
    {
        // Mute
        ImGui::text("Mute");

        ImGui::sameLine();
        if (UI::togglePushButton(muted ? "🔇##Mute" : "🔊##Mute", &muted, ImVec2(ImGui::GetFrameHeight(), ImGui::GetFrameHeight())))
        {
            if (loaded)
            {
                audioService->setMuted(muted);
            }
        }

        if (ImGui::isItemHovered())
        {
            ImGui::setTooltip(muted ? "Unmute" : "Mute");
        }

        // Volume
        ImGui::sameLine();
        ImGui::SeparatorEx(ImGuiSeparatorFlags_Vertical);

        ImGui::sameLine();
        ImGui::text("Volume");

        ImGui::sameLine();
        {
            float const btnSize = ImGui::GetFrameHeight();
            if (ImGui::button("🔉##VolDown", ImVec2(btnSize, btnSize)))
            {
                volume = std::clamp(volume - 0.05f, 0.0f, 1.0f);

                if (loaded)
                {
                    audioService->setVolume(volume);
                }
            }
            if (ImGui::isItemHovered())
            {
                ImGui::setTooltip("Decrease volume");
            }
        }

        ImGui::sameLine();
        ImGui::setNextItemWidth(220.0f);
        if (ImGui::SliderFloat("##status_vol", &volume, 0.0f, 1.0f, ""))
        {
            if (loaded)
            {
                audioService->setVolume(volume);
            }
        }

        ImGui::sameLine();
        {
            float const btnSize = ImGui::GetFrameHeight();
            if (ImGui::button("🔊##VolUp", ImVec2(btnSize, btnSize)))
            {
                volume = std::clamp(volume + 0.05f, 0.0f, 1.0f);

                if (loaded)
                {
                    audioService->setVolume(volume);
                }
            }
            if (ImGui::isItemHovered())
            {
                ImGui::setTooltip("Increase volume");
            }
        }

        // Balance
        ImGui::sameLine();
        ImGui::SeparatorEx(ImGuiSeparatorFlags_Vertical);

        ImGui::sameLine();
        ImGui::text("Balance");

        ImGui::sameLine();
        ImGui::text("⬅️➡️");

        ImGui::sameLine();
        ImGui::text("Left");

        ImGui::sameLine();
        ImGui::setNextItemWidth(260.0f);
        {
            if (ImGui::SliderFloat("##status_pan", &pan, -1.0f, 1.0f, ""))
            {
                if (loaded)
                {
                    audioService->setPan(pan);
                    if (playing)
                    {
                        double sec = audioService->getPlaybackPositionSeconds();
                        Data::Audio const& info = audio;

                        if (info.sampleRate > 0)
                        {
                            double elapsed = (sec > 0.0 ? sec * static_cast<double>(std::max(0.001f, playbackRate)) : uiPlaySeconds);
                            int64 frames = static_cast<int64>(elapsed * static_cast<double>(info.sampleRate));
                            int64 total = numFrames;
                            int64 newOffset = startFrameOffset + frames;

                            if (total > 0 && newOffset >= total)
                            {
                                newOffset = total - 1;
                            }

                            if (newOffset < 0)
                            {
                                newOffset = 0;
                            }

                            pausedFrameOffset = newOffset;
                        }

                        startPlayback();
                    }
                }
            }
        }

        ImGui::sameLine();
        ImGui::text("Right");

        ImGui::sameLine();
        ImGui::SeparatorEx(ImGuiSeparatorFlags_Vertical);

        ImGui::sameLine();
        ImGui::text("Speed");

        ImGui::sameLine();
        ImGui::setNextItemWidth(160.0f);
        if (ImGui::SliderFloat("##playback_speed", &playbackRate, 0.25f, 4.0f, "%.2fx"))
        {
            if (loaded)
            {
                audioService->setPlaybackRate(playbackRate);
            }
        }
    }

    void AudioView::renderWaveformPanel()
    {
        float const availW = ImGui::getContentSize().x;
        float const availH = ImGui::getContentSize().y;
        drawTimeRuler(availW);
        ImGui::separator();
        handleInput(availW);
        drawWaveform(previewWaveform, availH - 24.0f);
    }

    void AudioView::renderInfoPanel()
    {
        Data::Audio const& info = audio;

        ImGui::text("Data Inspector");

        ImGui::separator();

        if (ImGui::beginTable("InspectorTable", 2, ImGui::TableFlags::SizingStretchProp | ImGui::TableFlags::RowBg | ImGui::TableFlags::BordersInnerV | ImGui::TableFlags::NoSavedSettings))
        {
            ImGui::tableSetupColumn("Type", ImGui::TableColumnFlags::WidthFixed, 140.0f);
            ImGui::tableSetupColumn("Value", ImGui::TableColumnFlags::WidthStretch);
            ImGui::tableHeadersRow();

            auto addRow = [](char const* key, char const* value)
            {
                ImGui::tableNextRow();

                ImGui::tableSetColumnIndex(0);
                ImGui::text(key);

                ImGui::tableSetColumnIndex(1);
                ImGui::text(value);
            };

            char buf[128];
            snprintf(buf, sizeof(buf), "%d Hz", info.sampleRate);
            addRow("Sample Rate", buf);
            snprintf(buf, sizeof(buf), "%d", info.channelCount);
            addRow("Channels", buf);
            snprintf(buf, sizeof(buf), "%.2f s", info.getDurationSeconds());
            addRow("Duration", buf);
            char const* layout = info.channelLayout.isEmpty() ? "-" : std::string(info.channelLayout).c_str();
            addRow("Layout", layout);

            if (!info.metadata.isEmpty())
            {
                for (auto const& kv : info.metadata)
                {
                    addRow(std::string(kv.first).c_str(), std::string(kv.second).c_str());
                }
            }

            ImGui::endTable();
        }
    }

    void AudioView::renderAnalyzerPanel()
    {
        ImGui::text("Spectrum Analyzer");

        ImGui::separator();

        // Controls
        ImGui::setNextItemWidth(120.0f);
        int minFft = 256, maxFft = 4096;
        int prevSize = analyzerFFTSize;
        if (ImGui::SliderInt("FFT size", &analyzerFFTSize, minFft, maxFft))
        {
            // round to nearest power of two
            int s = 256;
            while (s < analyzerFFTSize)
                s <<= 1;
            int lower = s >> 1;
            analyzerFFTSize = (std::abs(analyzerFFTSize - lower) < std::abs(analyzerFFTSize - s)) ? lower : s;
            analyzerFFTSize = std::clamp(analyzerFFTSize, 256, 4096);
        }
        ImGui::sameLine();
        ImGui::setNextItemWidth(160.0f);
        ImGui::SliderFloat("Smoothing", &analyzerSmoothing, 0.0f, 0.98f, "%.2f");

        if (prevSize != analyzerFFTSize)
        {
            analyzerInitialized = false;
        }

        // Draw spectrum as vertical bars on log frequency axis
        ImDrawList* draw = ImGui::GetWindowDrawList();
        ImVec2 p0 = ImGui::GetCursorScreenPos();
        ImVec2 avail = ImGui::getContentSize();
        float width = std::max(10.0f, avail.x);
        float height = std::max(120.0f, avail.y - 4.0f);
        ImVec2 p1 = ImVec2(p0.x + width, p0.y + height);

        ImU32 bg = IM_COL32(16, 16, 18, 255);
        ImU32 grid = IM_COL32(60, 60, 60, 255);
        ImU32 fill = IM_COL32(0, 200, 255, 255);

        draw->AddRectFilled(p0, p1, bg);
        draw->AddRect(p0, p1, grid);

        // Grid lines
        for (int i = 1; i <= 4; ++i)
        {
            float y = p0.y + height * (i / 5.0f);
            draw->AddLine(ImVec2(p0.x, y), ImVec2(p1.x, y), grid);
        }

        // Find sample rate for frequency mapping
        int sr = sampleRate > 0 ? sampleRate : (loaded ? audio.sampleRate : 44100);
        int bins = static_cast<int>(analyzerSpectrum.getCount());
        if (bins <= 0)
        {
            ImGui::textDisabled("No spectrum data");
            return;
        }

        // Log-frequency mapping from 20 Hz .. sr/2
        float fMin = 20.0f;
        float fMax = std::max(1000.0f, 0.5f * static_cast<float>(sr));
        float logMin = log10f(fMin);
        float logMax = log10f(fMax);

        int numBars = static_cast<int>(width / 4.0f);
        numBars = std::clamp(numBars, 32, 512);
        float barW = (width - 2.0f) / static_cast<float>(numBars);

        auto magAtFreq = [&](float freq) -> float
        {
            // bin k corresponds to frequency k * sr / N
            float k = freq * static_cast<float>(analyzerFFTSize) / static_cast<float>(sr);
            int i0 = std::clamp(static_cast<int>(floorf(k)), 0, bins - 1);
            int i1 = std::clamp(i0 + 1, 0, bins - 1);
            float t = std::clamp(k - floorf(k), 0.0f, 1.0f);
            return analyzerSpectrum[i0] * (1.0f - t) + analyzerSpectrum[i1] * t;
        };

        for (int i = 0; i < numBars; ++i)
        {
            float x0 = p0.x + i * barW + 1.0f;
            float x1 = x0 + (barW - 1.0f);
            float t = static_cast<float>(i) / static_cast<float>(numBars);
            float f = powf(10.0f, logMin + t * (logMax - logMin));
            float m = magAtFreq(f);

            // Convert to dB-ish scale then normalize 0..1 for drawing
            float db = 20.0f * log10f(std::max(1e-6f, m));
            float norm = std::clamp((db + 80.0f) / 80.0f, 0.0f, 1.0f);
            float y1 = p1.y - norm * (height - 2.0f);
            draw->AddRectFilled(ImVec2(x0, y1), ImVec2(x1, p1.y - 1.0f), fill);
        }

        ImGui::dummy(ImVec2(width, height));
    }

    // Initialize analyzer buffers and window
    void AudioView::ensureAnalyzer()
    {
        if (analyzerInitialized)
            return;

        analyzerWindow.resize(analyzerFFTSize);
        analyzerSpectrum.replaceAll(analyzerFFTSize / 2, 0.0f);

        // Hann window
        for (int n = 0; n < analyzerFFTSize; ++n)
        {
            analyzerWindow[n] = 0.5f * (1.0f - cosf(MathUtilities::Tau * n / (analyzerFFTSize - 1)));
        }

        analyzerInitialized = true;
    }

    // Very small in-place radix-2 Cooley–Tukey FFT for real input via complex array
    static void fftComplex(Vector<std::complex<float>>& a)
    {
        usize const n = a.getCount();
        // bit-reversal permutation
        for (usize i = 1, j = 0; i < n; ++i)
        {
            usize bit = n >> 1;

            for (; j & bit; bit >>= 1)
            {
                j ^= bit;
            }

            j ^= bit;

            if (i < j)
            {
                std::swap(a[i], a[j]);
            }
        }

        for (usize len = 2; len <= n; len <<= 1)
        {
            float ang = -MathUtilities::Tau / static_cast<float>(len);
            std::complex<float> wlen = {cosf(ang), sinf(ang)};

            for (usize i = 0; i < n; i += len)
            {
                std::complex<float> w = {1.0f, 0.0f};

                for (usize j = 0; j < len / 2; ++j)
                {
                    std::complex<float> u = a[i + j];
                    std::complex<float> v = a[i + j + len / 2] * w;
                    a[i + j] = u + v;
                    a[i + j + len / 2] = u - v;
                    w *= wlen;
                }
            }
        }
    }

    void AudioView::updateAnalyzerSpectrum(float deltaTime)
    {
        analyzerUpdateTimer += deltaTime;

        // Update at ~60 Hz
        if (analyzerUpdateTimer < (1.0f / 60.0f))
        {
            return;
        }

        analyzerUpdateTimer = 0.0f;

        if (!audio.getIsValid() || analyzerFFTSize <= 0 || cachedSamples.isEmpty())
        {
            return;
        }

        ensureAnalyzer();

        // Determine current frame position (paused or playing)
        int sr = audio.sampleRate > 0 ? audio.sampleRate : 44100;
        double tSec = 0.0;
        if (audioService != nullptr && audioService->isPlaying())
        {
            double backend = audioService->getPlaybackPositionSeconds();
            if (backend > 0.0)
            {
                tSec = backend * static_cast<double>(std::max(0.001f, playbackRate)) + static_cast<double>(startFrameOffset) / static_cast<double>(std::max(1, sr));
            }
            else
            {
                tSec = uiPlaySeconds + static_cast<double>(startFrameOffset) / static_cast<double>(std::max(1, sr));
            }
        }
        else if (pausedFrameOffset > 0)
        {
            tSec = static_cast<double>(pausedFrameOffset) / static_cast<double>(std::max(1, sr));
        }
        else
        {
            tSec = 0.0;
        }

        // Choose window centered on tSec
        usize center = static_cast<usize>(tSec * static_cast<double>(sr));
        if (center >= static_cast<usize>(audio.frameCount))
            center = static_cast<usize>(audio.frameCount > 0 ? audio.frameCount - 1 : 0);

        int channels = std::max(1, audio.channelCount);
        int N = analyzerFFTSize;
        usize half = static_cast<usize>(N / 2);
        usize start = (center > half ? center - half : 0);
        if (start + static_cast<usize>(N) > static_cast<usize>(audio.frameCount))
        {
            if (static_cast<usize>(audio.frameCount) > static_cast<usize>(N))
                start = static_cast<usize>(audio.frameCount) - static_cast<usize>(N);
            else
                start = 0;
        }

        Vector<std::complex<float>> buf(static_cast<usize>(N));

        for (int n = 0; n < N; ++n)
        {
            usize frame = start + static_cast<usize>(n);
            if (frame >= static_cast<usize>(audio.frameCount))
                break;
            usize base = frame * static_cast<usize>(channels);
            float l = cachedSamples[base + 0];
            float r = (channels >= 2) ? cachedSamples[base + 1] : l;
            float mono = 0.5f * (l + r);
            float w = analyzerWindow[static_cast<usize>(n) % analyzerWindow.getCount()];
            buf[static_cast<usize>(n)] = std::complex<float>(mono * w, 0.0f);
        }

        fftComplex(buf);

        // Magnitude spectrum 0..N/2
        float alpha = std::clamp(analyzerSmoothing, 0.0f, 0.98f);
        usize bins = static_cast<usize>(N / 2);
        if (analyzerSpectrum.getCount() != bins)
            analyzerSpectrum.replaceAll(bins, 0.0f);

        for (usize k = 0; k < bins; ++k)
        {
            float re = buf[k].real();
            float im = buf[k].imag();
            float mag = sqrtf(re * re + im * im) / static_cast<float>(N);
            // Simple smoothing (max hold with decay)
            analyzerSpectrum[k] = std::max(mag, alpha * analyzerSpectrum[k] + (1.0f - alpha) * mag);
        }
    }

    void AudioView::renderSpectrogramPanel()
    {
        ImGui::text("Spectrogram");

        ImGui::separator();

        // Controls
        int prevN = spectrogramFFTSize;
        ImGui::setNextItemWidth(120.0f);
        if (ImGui::SliderInt("FFT size##spec", &spectrogramFFTSize, 256, 4096))
        {
            int s = 256;
            while (s < spectrogramFFTSize)
                s <<= 1;
            int lower = s >> 1;
            spectrogramFFTSize = (std::abs(spectrogramFFTSize - lower) < std::abs(spectrogramFFTSize - s)) ? lower : s;
            spectrogramFFTSize = std::clamp(spectrogramFFTSize, 256, 4096);
        }
        ImGui::sameLine();
        ImGui::setNextItemWidth(160.0f);
        ImGui::SliderFloat("Rate (cols/s)", &spectrogramUpdateRate, 5.0f, 120.0f, "%.0f");
        ImGui::sameLine();
        ImGui::setNextItemWidth(140.0f);
        ImGui::SliderInt("Rows", &spectrogramRows, 64, 512);

        if (prevN != spectrogramFFTSize)
        {
            spectrogramInitialized = false;
        }

        // Ensure buffers (drawing uses buffered data even if paused)
        ensureSpectrogram();

        // Draw heatmap using immediate geometry (no texture dependency)
        ImDrawList* draw = ImGui::GetWindowDrawList();
        ImVec2 p0 = ImGui::GetCursorScreenPos();
        ImVec2 avail = ImGui::getContentSize();
        float width = std::max(80.0f, avail.x);
        float height = std::max(80.0f, avail.y - 4.0f);
        ImVec2 p1 = ImVec2(p0.x + width, p0.y + height);

        ImU32 bg = IM_COL32(12, 12, 12, 255);
        ImU32 grid = IM_COL32(50, 50, 50, 255);
        draw->AddRectFilled(p0, p1, bg);
        draw->AddRect(p0, p1, grid);

        int colsAvail = std::min(spectrogramColumnsFilled, spectrogramCapacity);
        if (colsAvail <= 0)
        {
            ImGui::textDisabled("No data");
            return;
        }

        int rows = spectrogramRows;
        rows = std::min(rows, spectrogramFFTSize / 2);

        float cellW = width / static_cast<float>(std::max(1, colsAvail));
        float cellH = height / static_cast<float>(std::max(1, rows));

        auto sampleCell = [&](int colIdx, int rowIdx) -> float
        {
            // Map UI rowIdx (0=bottom low freq) to FFT bin
            int k = static_cast<int>(static_cast<float>(rowIdx) / std::max(1, rows - 1) * (spectrogramFFTSize / 2 - 1));
            k = std::clamp(k, 0, spectrogramFFTSize / 2 - 1);
            int head = spectrogramWriteColumn % spectrogramCapacity;
            int c = (head - colIdx - 1);
            while (c < 0)
                c += spectrogramCapacity;
            c %= spectrogramCapacity;
            usize idx = static_cast<usize>(c) * static_cast<usize>(spectrogramRows) + static_cast<usize>(rowIdx);
            if (idx < spectrogramData.getCount())
                return spectrogramData[idx];
            return 0.0f;
        };

        auto colorMap = [&](float v) -> ImU32
        {
            v = std::clamp(v, 0.0f, 1.0f);
            // Inferno-like gradient (approx)
            float r = std::min(1.0f, std::max(0.0f, 1.5f * v));
            float g = std::min(1.0f, std::max(0.0f, 1.5f * (v - 0.33f)));
            float b = std::min(1.0f, std::max(0.0f, 1.5f * (v - 0.66f)));
            return ImGui::ColorConvertFloat4ToU32(ImVec4(r, g, b, 1.0f));
        };

        for (int x = 0; x < colsAvail; ++x)
        {
            float x0 = p0.x + (colsAvail - 1 - x) * cellW;
            float x1 = x0 + cellW + 1.0f;

            for (int y = 0; y < rows; ++y)
            {
                float y1 = p1.y - y * cellH;
                float y0 = y1 - cellH;
                float v = sampleCell(x, y);
                draw->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), colorMap(v));
            }
        }

        ImGui::dummy(ImVec2(width, height));
    }

    void AudioView::renderLevelsPanel()
    {
        ImGui::text("Levels");

        ImGui::separator();

        // Ensure drawing even when paused (values freeze)
        ImDrawList* draw = ImGui::GetWindowDrawList();
        ImVec2 p0 = ImGui::GetCursorScreenPos();
        ImVec2 avail = ImGui::getContentSize();
        float width = std::max(60.0f, avail.x);
        float height = std::max(60.0f, avail.y - 4.0f);
        ImVec2 p1 = ImVec2(p0.x + width, p0.y + height);

        bool vertical = (height >= width * 1.2f);

        ImU32 bg = IM_COL32(16, 16, 18, 255);
        ImU32 border = IM_COL32(60, 60, 60, 255);
        ImU32 peakCol = IM_COL32(0, 200, 255, 255);
        ImU32 rmsCol = IM_COL32(255, 128, 0, 220);
        ImU32 clipCol = IM_COL32(255, 64, 64, 255);

        draw->AddRectFilled(p0, p1, bg);
        draw->AddRect(p0, p1, border);

        // Compute bar areas (stereo)
        if (vertical)
        {
            float gap = 8.0f;
            float barW = (width - gap * 3.0f) * 0.5f;
            float xL0 = p0.x + gap;
            float xL1 = xL0 + barW;
            float xR0 = xL1 + gap;
            float xR1 = xR0 + barW;

            auto drawBar = [&](int ch, float x0, float x1)
            {
                // Scale dB range -60..0 dB
                auto toY = [&](float v01)
                {
                    return p1.y - (p1.y - p0.y - 2.0f) * v01;
                };
                float peak = levelPeak[ch];
                float rms = levelRMS[ch];
                float hold = levelPeakHold[ch];

                float yPeak = toY(peak);
                float yRms = toY(rms);
                float yHold = toY(hold);

                draw->AddRectFilled(ImVec2(x0, yPeak), ImVec2(x1, p1.y - 1.0f), peakCol);
                draw->AddLine(ImVec2(x0, yRms), ImVec2(x1, yRms), rmsCol, 2.0f);
                draw->AddLine(ImVec2(x0, yHold), ImVec2(x1, yHold), clipCol, 2.0f);
            };

            drawBar(0, xL0, xL1);
            drawBar(1, xR0, xR1);
        }
        else
        {
            float gap = 8.0f;
            float barH = (height - gap * 3.0f) * 0.5f;
            float yT1 = p0.y + gap + barH;
            float yB0 = yT1 + gap;
            float yB1 = yB0 + barH;

            auto drawBar = [&](int ch, float y0, float y1)
            {
                // Scale to width
                auto toX = [&](float v01)
                {
                    return p0.x + (width - 2.0f) * v01;
                };
                float peak = levelPeak[ch];
                float rms = levelRMS[ch];
                float hold = levelPeakHold[ch];

                float xPeak = toX(peak);
                float xRms = toX(rms);
                float xHold = toX(hold);

                draw->AddRectFilled(ImVec2(p0.x + 1.0f, y0), ImVec2(xPeak, y1), peakCol);
                draw->AddLine(ImVec2(xRms, y0), ImVec2(xRms, y1), rmsCol, 2.0f);
                draw->AddLine(ImVec2(xHold, y0), ImVec2(xHold, y1), clipCol, 2.0f);
            };

            drawBar(0, p0.y + gap, yT1);
            drawBar(1, yB0, yB1);
        }

        ImGui::dummy(ImVec2(width, height));
    }

    void AudioView::ensureSpectrogram()
    {
        if (spectrogramInitialized)
            return;

        spectrogramWindow.resize(spectrogramFFTSize);
        for (int n = 0; n < spectrogramFFTSize; ++n)
        {
            spectrogramWindow[n] = 0.5f * (1.0f - cosf(MathUtilities::Tau * n / (spectrogramFFTSize - 1)));
        }

        spectrogramScratch.replaceAll(spectrogramFFTSize / 2, 0.0f);
        spectrogramCapacity = std::clamp(spectrogramCapacity, 256, 4096);
        spectrogramRows = std::clamp(spectrogramRows, 64, 512);
        spectrogramData.replaceAll(static_cast<usize>(spectrogramCapacity) * static_cast<usize>(spectrogramRows), 0.0f);
        spectrogramWriteColumn = 0;
        spectrogramColumnsFilled = 0;
        spectrogramInitialized = true;
    }

    void AudioView::updateSpectrogram(float deltaTime)
    {
        spectrogramUpdateTimer += deltaTime;
        float target = 1.0f / std::max(1.0f, spectrogramUpdateRate);
        if (spectrogramUpdateTimer < target)
        {
            return;
        }

        spectrogramUpdateTimer = 0.0f;

        if (!audio.getIsValid() || cachedSamples.isEmpty())
        {
            return;
        }

        ensureSpectrogram();

        int sr = std::max(1, audio.sampleRate);
        // Compute time for the next column: follow playhead if playing, otherwise paused frame
        double tSec = 0.0;
        if (audioService != nullptr && audioService->isPlaying())
        {
            double backend = audioService->getPlaybackPositionSeconds();
            if (backend > 0.0)
            {
                tSec = backend + static_cast<double>(startFrameOffset) / static_cast<double>(sr);
            }
            else
            {
                tSec = uiPlaySeconds + static_cast<double>(startFrameOffset) / static_cast<double>(sr);
            }
        }
        else if (pausedFrameOffset > 0)
        {
            tSec = static_cast<double>(pausedFrameOffset) / static_cast<double>(sr);
        }
        else
        {
            tSec = 0.0;
        }

        // Window end at tSec; take last N samples ending at this time
        int N = spectrogramFFTSize;
        usize endFrame = static_cast<usize>(std::clamp(tSec * static_cast<double>(sr), 0.0, static_cast<double>(std::max<int64>(0, audio.frameCount - 1))));
        usize startFrame = (endFrame > static_cast<usize>(N) ? endFrame - static_cast<usize>(N) : 0);
        if (startFrame + static_cast<usize>(N) > static_cast<usize>(audio.frameCount))
        {
            if (static_cast<usize>(audio.frameCount) > static_cast<usize>(N))
            {
                startFrame = static_cast<usize>(audio.frameCount) - static_cast<usize>(N);
            }
            else
            {
                startFrame = 0;
            }
        }

        Vector<std::complex<float>> buf(static_cast<usize>(N));
        int channels = std::max(1, audio.channelCount);
        for (int n = 0; n < N; ++n)
        {
            usize frame = startFrame + static_cast<usize>(n);
            if (frame >= static_cast<usize>(audio.frameCount))
            {
                break;
            }

            usize base = frame * static_cast<usize>(channels);
            float l = cachedSamples[base + 0];
            float r = (channels >= 2) ? cachedSamples[base + 1] : l;
            float mono = 0.5f * (l + r);
            float w = spectrogramWindow[static_cast<usize>(n) % spectrogramWindow.getCount()];
            buf[static_cast<usize>(n)] = std::complex<float>(mono * w, 0.0f);
        }

        fftComplex(buf);

        // Fill scratch (magnitudes)
        usize bins = static_cast<usize>(N / 2);
        spectrogramScratch.resize(bins);
        for (usize k = 0; k < bins; ++k)
        {
            float re = buf[k].real();
            float im = buf[k].imag();
            float mag = sqrtf(re * re + im * im) / static_cast<float>(N);

            // Convert to pseudo-dB 0..1
            float db = 20.0f * log10f(std::max(1e-6f, mag));
            float norm = std::clamp((db + 80.0f) / 80.0f, 0.0f, 1.0f);
            spectrogramScratch[k] = norm;
        }

        // Resample bins to desired rows (linear in frequency bins)
        for (int row = 0; row < spectrogramRows; ++row)
        {
            float t = static_cast<float>(row) / std::max(1, spectrogramRows - 1);
            float fk = t * static_cast<float>(bins - 1);
            int i0 = std::clamp(static_cast<int>(floorf(fk)), 0, static_cast<int>(bins - 1));
            int i1 = std::clamp(i0 + 1, 0, static_cast<int>(bins - 1));
            float w = fk - floorf(fk);
            float v = spectrogramScratch[static_cast<usize>(i0)] * (1.0f - w) + spectrogramScratch[static_cast<usize>(i1)] * w;

            usize col = static_cast<usize>(spectrogramWriteColumn % spectrogramCapacity);
            usize idx = col * static_cast<usize>(spectrogramRows) + static_cast<usize>(row);
            if (idx < spectrogramData.getCount())
            {
                spectrogramData[idx] = v;
            }
        }

        spectrogramWriteColumn = (spectrogramWriteColumn + 1) % spectrogramCapacity;
        spectrogramColumnsFilled = std::min(spectrogramColumnsFilled + 1, spectrogramCapacity);
    }

    void AudioView::updateLevels(float deltaTime)
    {
        if (!audio.getIsValid() || cachedSamples.isEmpty())
        {
            return;
        }

        int sr = std::max(1, audio.sampleRate);
        double tSec = 0.0;
        if (audioService && audioService->isPlaying())
        {
            double backend = audioService->getPlaybackPositionSeconds();
            double elapsed = (backend > 0.0 ? backend * static_cast<double>(std::max(0.001f, playbackRate)) : uiPlaySeconds);
            tSec = elapsed + static_cast<double>(startFrameOffset) / static_cast<double>(sr);
        }
        else if (pausedFrameOffset > 0)
        {
            tSec = static_cast<double>(pausedFrameOffset) / static_cast<double>(sr);
        }
        else
        {
            tSec = 0.0;
        }

        int channels = std::max(1, audio.channelCount);
        usize center = static_cast<usize>(std::clamp(tSec * static_cast<double>(sr), 0.0, static_cast<double>(std::max<int64>(0, audio.frameCount - 1))));
        int windowFrames = std::max(1, static_cast<int>(levelWindowSeconds * static_cast<float>(sr)));
        usize start = (center > static_cast<usize>(windowFrames) ? center - static_cast<usize>(windowFrames) : 0);
        usize end = std::min(static_cast<usize>(audio.frameCount), start + static_cast<usize>(windowFrames));

        float peak[2] = {0.0f, 0.0f};
        float rmsAcc[2] = {0.0f, 0.0f};
        usize count = 0;
        for (usize i = start; i < end; ++i)
        {
            usize base = i * static_cast<usize>(channels);
            float l = cachedSamples[base + 0];
            float r = (channels >= 2) ? cachedSamples[base + 1] : l;

            float al = fabsf(l);
            float ar = fabsf(r);
            if (al > peak[0])
            {
                peak[0] = al;
            }

            if (ar > peak[1])
            {
                peak[1] = ar;
            }

            rmsAcc[0] += l * l;
            rmsAcc[1] += r * r;
            ++count;
        }

        if (count > 0)
        {
            float rmsL = sqrtf(rmsAcc[0] / static_cast<float>(count));
            float rmsR = sqrtf(rmsAcc[1] / static_cast<float>(count));
            float alpha = std::clamp(levelRmsSmoothing, 0.0f, 0.98f);
            levelRMS[0] = alpha * levelRMS[0] + (1.0f - alpha) * rmsL;
            levelRMS[1] = alpha * levelRMS[1] + (1.0f - alpha) * rmsR;
            levelPeak[0] = peak[0];
            levelPeak[1] = peak[1];

            // Peak-hold decay
            float decay = std::clamp(levelHoldDecayPerSecond * deltaTime, 0.0f, 1.0f);

            for (int ch = 0; ch < 2; ++ch)
            {
                levelPeakHold[ch] = std::max(levelPeakHold[ch] - decay, levelPeak[ch]);
            }
        }
    }

    void AudioView::clearLevels()
    {
        levelPeak[0] = levelPeak[1] = 0.0f;
        levelPeakHold[0] = levelPeakHold[1] = 0.0f;
        levelRMS[0] = levelRMS[1] = 0.0f;
    }

    void AudioView::clearAnalyzer()
    {
        analyzerSpectrum.removeAll();
        analyzerWindow.removeAll();
        analyzerInitialized = false;
        analyzerUpdateTimer = 0.0f;
    }

    void AudioView::clearSpectrogram()
    {
        spectrogramData.removeAll();
        spectrogramScratch.removeAll();
        spectrogramWindow.removeAll();
        spectrogramWriteColumn = 0;
        spectrogramColumnsFilled = 0;
        spectrogramUpdateTimer = 0.0f;
        spectrogramInitialized = false;
    }

    void AudioView::drawWaveform(Vector<float> const& mono, float height)
    {
        if (mono.isEmpty())
        {
            ImGui::text("(no data)");
            return;
        }

        ImDrawList* draw = ImGui::GetWindowDrawList();
        ImVec2 p0_all = ImGui::GetCursorScreenPos();
        ImVec2 p1_all = ImVec2(p0_all.x + ImGui::getContentSize().x, p0_all.y + height);

        // Reserve left area for vertical ruler
        float const rulerW = 56.0f;
        ImVec2 p0 = ImVec2(p0_all.x + rulerW, p0_all.y);
        ImVec2 p1 = ImVec2(p0.x + std::max(0.0f, p1_all.x - p0.x), p0.y + height);

        // Colors from settings
        ImU32 bgCol = ImGui::ColorConvertFloat4ToU32(UI::toImVec4(ExtensionSettings::get<Mosaic::Color>("ui/audioBackgroundColor")));

        // Background
        draw->AddRectFilled(p0, p1, bgCol);
        draw->AddRect(p0, p1, IM_COL32(60, 60, 60, 255));

        // Vertical ruler background
        ImVec2 r0 = p0_all;
        ImVec2 r1 = ImVec2(p0_all.x + rulerW, p0_all.y + height);
        draw->AddRectFilled(r0, r1, IM_COL32(28, 28, 28, 255));
        draw->AddRect(r0, r1, IM_COL32(60, 60, 60, 255));

        int const totalSamples = static_cast<int>(mono.getCount());
        int const viewSamples = std::max(1, static_cast<int>(std::ceil(static_cast<float>(totalSamples) / zoom)));
        if (viewSamples <= 0 || totalSamples <= 0)
        {
            return;
        }

        float const midY = (p0.y + p1.y) * 0.5f;
        float const amp = (p1.y - p0.y) * 0.45f * gain;

        // Vertical ruler ticks (linear amplitude scale)
        struct Tick
        {
            float value;
            const char* label;
        };

        Tick ticks[] = {
            {1.0f, "+1.0"},
            {0.5f, "+0.5"},
            {0.0f, " 0.0"},
            {-0.5f, "-0.5"},
            {-1.0f, "-1.0"},
        };

        for (Tick const& t : ticks)
        {
            float y = midY - t.value * ((p1.y - p0.y) * 0.45f);
            y = std::clamp(y, p0.y, p1.y);

            // grid line across waveform
            ImU32 gridCol = IM_COL32(70, 70, 70, 255);
            draw->AddLine(ImVec2(p0.x, y), ImVec2(p1.x, y), gridCol);

            // tick line and label on ruler
            ImU32 tickCol = IM_COL32(150, 150, 150, 255);
            draw->AddLine(ImVec2(r1.x - 8.0f, y), ImVec2(r1.x - 2.0f, y), tickCol);
            draw->AddText(ImVec2(r0.x + 4.0f, y - ImGui::GetTextLineHeight() * 0.5f), IM_COL32(200, 200, 200, 255), t.label);
        }

        // Compute window based on scroll
        int const startIndex = std::clamp(static_cast<int>((totalSamples - viewSamples) * scroll), 0, std::max(0, totalSamples - viewSamples));

        // Draw min/max envelope bins
        int const samplesPerPixel = std::max(1, static_cast<int>(viewSamples / std::max(1.0f, (p1.x - p0.x))));
        int const totalBins = static_cast<int>((p1.x - p0.x));

        // Fetch colors from settings
        ImU32 color = ImGui::ColorConvertFloat4ToU32(UI::toImVec4(ExtensionSettings::get<Mosaic::Color>("ui/audioWaveformColor")));
        ImU32 playheadCol = ImGui::ColorConvertFloat4ToU32(UI::toImVec4(ExtensionSettings::get<Mosaic::Color>("ui/audioPlayheadColor")));

        bool const stereoEnv = (previewChannels >= 2 && envelopePoints > 0 && !leftEnvMin.isEmpty() && !rightEnvMin.isEmpty());
        bool const useLineMode = (viewSamples < totalBins * 2);

        if (useLineMode && !stereoEnv)
        {
            for (int i = 0; i < viewSamples - 1; ++i)
            {
                usize idx0 = static_cast<usize>(startIndex + i);
                usize idx1 = static_cast<usize>(startIndex + i + 1);
                
                if (idx0 >= mono.getCount() || idx1 >= mono.getCount())
                {
                    break;
                }
                
                float const t0 = static_cast<float>(i) / static_cast<float>(std::max(1, viewSamples - 1));
                float const t1 = static_cast<float>(i + 1) / static_cast<float>(std::max(1, viewSamples - 1));
                float const x0 = p0.x + t0 * (p1.x - p0.x);
                float const x1 = p0.x + t1 * (p1.x - p0.x);
                
                float const y0 = midY - mono[idx0] * amp;
                float const y1 = midY - mono[idx1] * amp;
                
                draw->AddLine(ImVec2(x0, y0), ImVec2(x1, y1), color, 1.5f);
            }
        }
        else
        {
            for (int bx = 0; bx < totalBins; ++bx)
        {
            usize start = static_cast<usize>(startIndex + bx * samplesPerPixel);
            usize end = std::min(mono.getCount(), start + static_cast<usize>(samplesPerPixel));
            if (start >= end)
            {
                continue;
            }

            float x = p0.x + static_cast<float>(bx);

            if (stereoEnv)
            {
                // Map preview sample position ratio to envelope index
                float ratioStart = static_cast<float>(start) / static_cast<float>(totalSamples);
                usize envIdx = static_cast<usize>(ratioStart * static_cast<float>(envelopePoints));
                if (envIdx >= envelopePoints)
                {
                    envIdx = envelopePoints - 1;
                }

                float lmin = leftEnvMin[envIdx];
                float lmax = leftEnvMax[envIdx];
                float rmin = rightEnvMin[envIdx];
                float rmax = rightEnvMax[envIdx];

                // Upper half = right channel, lower half = left channel (Audacity-like split)
                float halfAmp = (p1.y - p0.y) * 0.45f; // use same 90% height total
                float center = midY;

                if (viewMode == 0 || viewMode == 2)
                {
                    // Right (upper)
                    float ryMin = center - rmax * halfAmp;
                    float ryMax = center - rmin * halfAmp;
                    draw->AddLine(ImVec2(x, ryMin), ImVec2(x, ryMax), color);

                    // Left (lower)
                    float lyMin = center - lmax * (-halfAmp); // invert for lower half
                    float lyMax = center - lmin * (-halfAmp);
                    draw->AddLine(ImVec2(x, lyMin), ImVec2(x, lyMax), color);
                }

                if (viewMode == 1 || viewMode == 2)
                {
                    // Approximate dB using combined RMS of both channels at this bin
                    float lmag = std::max(std::fabs(lmin), std::fabs(lmax));
                    float rmag = std::max(std::fabs(rmin), std::fabs(rmax));
                    float vrms = 0.7071f * std::max(lmag, rmag);
                    float db = 20.0f * log10f(std::max(1e-6f, vrms));
                    float norm = std::clamp((db + 60.0f) / 60.0f, 0.0f, 1.0f);
                    float y = center - (norm * halfAmp);

                    ImU32 dbColor = IM_COL32(255, 128, 0, 200);
                    draw->AddLine(ImVec2(x, center), ImVec2(x, y), dbColor);
                }
            }
            else
            {
                // Mono path (or no env cache)
                float minV = 1.0f;
                float maxV = -1.0f;
                float rms = 0.0f;
                int cnt = 0;

                for (usize i = start; i < end; ++i)
                {
                    float v = mono[i];

                    if (v < minV)
                    {
                        minV = v;
                    }

                    if (v > maxV)
                    {
                        maxV = v;
                    }

                    rms += v * v;
                    ++cnt;
                }

                if (viewMode == 0 || viewMode == 2)
                {
                    float yMin = midY - maxV * amp;
                    float yMax = midY - minV * amp;
                    draw->AddLine(ImVec2(x, yMin), ImVec2(x, yMax), color);
                }

                if (viewMode == 1 || viewMode == 2)
                {
                    float mag = 0.0f;

                    if (cnt > 0)
                    {
                        float vrms = sqrtf(rms / static_cast<float>(cnt));
                        float db = 20.0f * log10f(std::max(1e-6f, vrms));
                        float norm = std::clamp((db + 60.0f) / 60.0f, 0.0f, 1.0f);
                        mag = norm;
                    }

                    float y = midY - (mag * (p1.y - p0.y) * 0.45f);
                    ImU32 dbColor = IM_COL32(255, 128, 0, 200);
                    draw->AddLine(ImVec2(x, midY), ImVec2(x, y), dbColor);
                }
            }
            }
        }

        // Playhead
        Data::Audio const& info = audio;
        double dur = info.getDurationSeconds();
        double tSec = 0.0;
        bool haveTime = false;

        if (audioService && audioService->isPlaying())
        {
            double backend = audioService->getPlaybackPositionSeconds();
            if (backend > 0.0)
            {
                tSec = backend + static_cast<double>(startFrameOffset) / static_cast<double>(std::max(1, info.sampleRate));
                haveTime = true;
            }
        }

        if (!haveTime)
        {
            if (playing)
            {
                tSec = uiPlaySeconds + static_cast<double>(startFrameOffset) / static_cast<double>(std::max(1, info.sampleRate));
                haveTime = true;
            }
            else if (pausedFrameOffset > 0 && info.sampleRate > 0)
            {
                tSec = static_cast<double>(pausedFrameOffset) / static_cast<double>(info.sampleRate);
                haveTime = true;
            }
            else if (!playing)
            {
                tSec = 0.0;
                haveTime = true;
            }
        }

        if (haveTime && dur > 0.0)
        {
            if (loop)
            {
                tSec = fmod(tSec, dur);
            }

            float ratio = static_cast<float>(tSec / dur);
            ratio = std::clamp(ratio, 0.0f, 1.0f);
            float windowStart = static_cast<float>(startIndex) / static_cast<float>(totalSamples);
            float windowEnd = static_cast<float>(startIndex + viewSamples) / static_cast<float>(totalSamples);
            float x = p0.x + (ratio - windowStart) / std::max(1e-6f, (windowEnd - windowStart)) * (p1.x - p0.x);
            draw->AddLine(ImVec2(x, p0.y), ImVec2(x, p1.y), playheadCol);
        }

        // Seeking with mouse: click/drag to new position
        auto applySeekAtMouse = [&](float mouseX)
        {
            Data::Audio const i = audio;
            double const durS = i.getDurationSeconds();
            if (durS <= 0.0 || i.sampleRate <= 0)
            {
                return;
            }

            float windowStart = static_cast<float>(startIndex) / static_cast<float>(totalSamples);
            float windowEnd = static_cast<float>(startIndex + viewSamples) / static_cast<float>(totalSamples);
            float ratioInRect = std::clamp((mouseX - p0.x) / std::max(1.0f, (p1.x - p0.x)), 0.0f, 1.0f);
            float targetRatio = windowStart + ratioInRect * std::max(0.0f, windowEnd - windowStart);
            double targetSec = std::clamp(static_cast<double>(targetRatio) * durS, 0.0, durS);
            int64 targetFrame = static_cast<int64>(targetSec * static_cast<double>(i.sampleRate));

            if (numFrames > 0 && targetFrame >= numFrames)
            {
                targetFrame = numFrames - 1;
            }

            pausedFrameOffset = std::max<int64>(0, targetFrame);
        };

        bool hovering = ImGui::isMouseHoveringRect(p0, p1);
        if (hovering && ImGui::isMouseClicked(ImGui::MouseButton::Left))
        {
            isSeeking = true;
            wasPlayingBeforeSeek = playing;

            if (playing)
            {
                stopPlayback();
            }

            applySeekAtMouse(ImGui::GetIO().MousePos.x);
        }

        if (isSeeking && ImGui::isMouseDown(ImGui::MouseButton::Left))
        {
            applySeekAtMouse(ImGui::GetIO().MousePos.x);
        }

        if (isSeeking && ImGui::isMouseReleased(ImGui::MouseButton::Left))
        {
            if (wasPlayingBeforeSeek)
            {
                startPlayback();
            }

            isSeeking = false;
        }

        ImGui::dummy(ImVec2((p1.x - p0.x) + rulerW, height));
    }

    void AudioView::handleInput(float contentWidth)
    {
        // Mouse wheel: zoom at cursor; Shift+wheel pan; middle drag pan
        if (ImGui::isWindowHovered(ImGui::HoveredFlags::ChildWindows))
        {
            float wheel = ImGui::GetIO().MouseWheel;
            bool zooming = fabsf(wheel) > 0.0f && !(ImGui::GetIO().KeyShift);

            if (zooming)
            {
                float mouseX = ImGui::GetMousePos().x - ImGui::GetCursorScreenPos().x;
                float pivot = std::clamp(mouseX / std::max(1.0f, contentWidth), 0.0f, 1.0f);
                float oldZoom = zoom;
                zoom = std::clamp(zoom * (wheel > 0.0f ? 0.9f : 1.1f), 1.0f, 32.0f);

                // Adjust scroll to keep pivot stable
                float view = 1.0f / zoom;
                float oldView = 1.0f / oldZoom;
                
                if (view < 1.0f)
                {
                    float start = scroll * (1.0f - oldView);
                    float newStart = start + pivot * (oldView - view);
                    scroll = std::clamp(newStart / std::max(1e-6f, (1.0f - view)), 0.0f, 1.0f);
                }
                else
                {
                    scroll = 0.0f;
                }
            }
            else if (fabsf(wheel) > 0.0f && ImGui::GetIO().KeyShift)
            {
                // Horizontal pan with Shift+wheel
                float view = 1.0f / zoom;
                
                if (view < 1.0f)
                {
                    float delta = (wheel > 0.0f ? -0.05f : 0.05f) * (1.0f - view);
                    scroll = std::clamp(scroll + delta, 0.0f, 1.0f);
                }
            }

            // Middle mouse drag to pan
            if (ImGui::isMouseDragging(ImGui::MouseButton::Middle))
            {
                ImVec2 drag = ImGui::GetIO().MouseDelta;
                float view = 1.0f / zoom;
                
                if (view < 1.0f)
                {
                    float dx = -drag.x / std::max(1.0f, contentWidth) * (1.0f - view);
                    scroll = std::clamp(scroll + dx, 0.0f, 1.0f);
                }
            }
        }
    }

    void AudioView::drawTimeRuler(float width)
    {
        Data::Audio const& info = audio;

        double const dur = info.getDurationSeconds();
        ImDrawList* draw = ImGui::GetWindowDrawList();
        ImVec2 p0 = ImGui::GetCursorScreenPos();
        ImVec2 p1 = ImVec2(p0.x + width, p0.y + 16.0f);

        draw->AddRectFilled(p0, p1, IM_COL32(28, 28, 28, 255));
        draw->AddRect(p0, p1, IM_COL32(60, 60, 60, 255));

        if (dur <= 0.0)
        {
            ImGui::dummy(ImVec2(width, 16.0f));
            return;
        }

        // Determine tick spacing ~ every 80 px, synced with zoom+scroll
        int totalSamples = static_cast<int>(previewWaveform.getCount());
        int viewSamples = static_cast<int>(totalSamples / std::max(1.0f, zoom));
        int startIndex = std::clamp(static_cast<int>((totalSamples - viewSamples) * scroll), 0, std::max(0, totalSamples - viewSamples));
        float windowStartRatio = totalSamples > 0 ? static_cast<float>(startIndex) / static_cast<float>(totalSamples) : 0.0f;
        float windowEndRatio = totalSamples > 0 ? static_cast<float>(startIndex + viewSamples) / static_cast<float>(totalSamples) : 1.0f;
        float windowDuration = static_cast<float>(dur) * (windowEndRatio - windowStartRatio);
        float pxPerSec = windowDuration > 0.0f ? static_cast<float>(width) / windowDuration : 1.0f;
        float targetPx = 80.0f;
        float rawStep = targetPx / std::max(1.0f, pxPerSec);

        // Round step to 1, 2, 5, 10...
        float scale = powf(10.0f, floorf(log10f(std::max(1e-6f, rawStep))));
        float mant = rawStep / scale;
        float step;

        if (mant < 1.5f)
        {
            step = 1.0f;
        }
        else if (mant < 3.5f)
        {
            step = 2.0f;
        }
        else if (mant < 7.5f)
        {
            step = 5.0f;
        }
        else
        {
            step = 10.0f;
        }

        step *= scale;

        int maxTicks = static_cast<int>(windowDuration / step) + 1;
        float startSec = static_cast<float>(dur) * windowStartRatio;

        // Choose label precision based on tick step
        int precision = 0;

        if (step < 1.0f)
        {
            precision = 1;
        }

        if (step < 0.1f)
        {
            precision = 2;
        }

        if (step < 0.01f)
        {
            precision = 3;
        }

        for (int i = 0; i <= maxTicks; ++i)
        {
            float t = startSec + i * step;
            float x = p0.x + (t - startSec) * pxPerSec;
            draw->AddLine(ImVec2(x, p0.y + 12.0f), ImVec2(x, p1.y), IM_COL32(120, 120, 120, 255));

            // Print seconds with adaptive precision to avoid repeated labels like "3s 3s 3s"
            char buf[32];
            snprintf(buf, sizeof(buf), "%.*fs", precision, t);
            draw->AddText(ImVec2(x + 2.0f, p0.y + 1.0f), IM_COL32(200, 200, 200, 255), buf);
        }

        ImGui::dummy(ImVec2(width, 16.0f));
    }

    void AudioView::ensureWaveform()
    {
        if (!previewWaveform.isEmpty())
        {
            return;
        }

        previewWaveform = generatePreviewWaveform(32768);
        Data::Audio const& info = audio;
        previewChannels = info.channelCount;
        sampleRate = info.sampleRate;
        numFrames = info.frameCount;

        buildStereoEnvelope();
    }

    void AudioView::buildStereoEnvelope()
    {
        leftEnvMin.removeAll();
        leftEnvMax.removeAll();
        rightEnvMin.removeAll();
        rightEnvMax.removeAll();
        envelopePoints = 0;

        if (!audio.getIsValid() || audio.channelCount == 0)
        {
            return;
        }

        int channels = audio.channelCount;
        usize frames = static_cast<usize>(audio.frameCount);
        usize targetPoints = 32768;

        if (targetPoints == 0 || frames == 0)
        {
            return;
        }

        usize chunk = std::max<usize>(1, frames / targetPoints);
        usize points = frames / chunk;
        
        if (points == 0)
        {
            return;
        }
        leftEnvMin.resize(points);
        leftEnvMax.resize(points);

        if (channels >= 2)
        {
            rightEnvMin.resize(points);
            rightEnvMax.resize(points);
        }

        for (usize p = 0; p < points; ++p)
        {
            usize start = p * chunk;
            usize end = std::min(frames, start + chunk);
            float lmin = 1.0f, lmax = -1.0f;
            float rmin = 1.0f, rmax = -1.0f;

            for (usize i = start; i < end; ++i)
            {
                usize base = i * static_cast<usize>(channels);
                float l = cachedSamples[base + 0];
                if (l < lmin)
                {
                    lmin = l;
                }

                if (l > lmax)
                {
                    lmax = l;
                }

                if (channels >= 2)
                {
                    float r = cachedSamples[base + 1];

                    if (r < rmin)
                    {
                        rmin = r;
                    }

                    if (r > rmax)
                    {
                        rmax = r;
                    }
                }
            }

            leftEnvMin[p] = lmin;
            leftEnvMax[p] = lmax;

            if (channels >= 2)
            {
                rightEnvMin[p] = rmin;
                rightEnvMax[p] = rmax;
            }
        }

        envelopePoints = points;
    }

    void AudioView::startPlayback()
    {
        if (!loaded)
        {
            return;
        }

        if (!audio.getIsValid() || cachedSamples.isEmpty())
        {
            return;
        }

        if (cachedSamples.isEmpty())
        {
            return;
        }

        float const* src = cachedSamples.asPointer();
        if (src == nullptr)
        {
            return;
        }

        // Configure backend volume, mute, pan, speed (looping handled manually)
        audioService->setVolume(volume);
        audioService->setMuted(muted);
        audioService->setPan(pan);
        audioService->setChannelMute(muteLeft, muteRight);
        audioService->setPlaybackRate(playbackRate);

        usize const total = static_cast<usize>(audio.frameCount);
        usize const offset = pausedFrameOffset > 0 && pausedFrameOffset < static_cast<int64>(total) ? static_cast<usize>(pausedFrameOffset) : 0;
        usize const framesToPlay = total - offset;

        if (audioService->play(src + offset * static_cast<usize>(audio.channelCount), framesToPlay, audio.sampleRate, audio.channelCount))
        {
            playing = true;

            // Reset offset after successful start
            pausedFrameOffset = 0;
            startFrameOffset = static_cast<int64>(offset);
            uiPlaySeconds = 0.0;
        }
    }

    void AudioView::stopPlayback()
    {
        if (audioService != nullptr && audioService->isPlaying())
        {
            audioService->stop();
        }

        playing = false;

        // Clear visualizations on STOP
        clearAnalyzer();
        clearSpectrogram();
        clearLevels();
    }

    void AudioView::pausePlayback()
    {
        if (playing)
        {
            // Just stop audio backend but keep visualization state (freeze)
            if (loaded)
            {
                audioService->stop();
            }
            playing = false;
        }
    }

    void AudioView::registerViewSettings(UI::ViewSettings& settings)
    {
        settings.registerKey<float>("zoom", 1.0f);
        settings.registerKey<float>("scroll", 0.0f);
        settings.registerKey<int>("viewMode", 0);
        settings.registerKey<float>("volume", 1.0f);
        settings.registerKey<float>("pan", 0.0f);
        settings.registerKey<bool>("loop", false);
        settings.registerKey<bool>("muted", false);
        settings.registerKey<float>("playbackRate", 1.0f);
    }

    void AudioView::saveViewState(UI::ViewSettings const& settings) const
    {
        settings.set<float>("zoom", zoom);
        settings.set<float>("scroll", scroll);
        settings.set<int>("viewMode", viewMode);
        settings.set<float>("volume", volume);
        settings.set<float>("pan", pan);
        settings.set<bool>("loop", loop);
        settings.set<bool>("muted", muted);
        settings.set<float>("playbackRate", playbackRate);
    }

    void AudioView::loadViewState(UI::ViewSettings const& settings)
    {
        zoom = std::clamp(settings.get<float>("zoom"), 1.0f, 32.0f);
        scroll = std::clamp(settings.get<float>("scroll"), 0.0f, 1.0f);
        viewMode = settings.get<int>("viewMode");
        volume = settings.get<float>("volume");
        pan = settings.get<float>("pan");
        loop = settings.get<bool>("loop");
        muted = settings.get<bool>("muted");
        playbackRate = settings.get<float>("playbackRate");
    }

    Vector<float> AudioView::generatePreviewWaveform(usize maxPoints) const
    {
        Vector<float> mono;
        if (!loaded)
        {
            return mono;
        }

        int const channels = audio.channelCount;
        int64 const frames = audio.frameCount;

        if (channels == 1)
        {
            if (static_cast<usize>(frames) <= maxPoints)
            {
                return cachedSamples;
            }

            Vector<float> downsampled;
            downsampled.resize(maxPoints);
            for (usize i = 0; i < maxPoints; ++i)
            {
                int64 frame = (i * frames) / maxPoints;
                downsampled[i] = cachedSamples[static_cast<usize>(frame)];
            }

            return downsampled;
        }

        mono.resize(static_cast<usize>(frames));
        for (int64 i = 0; i < frames; ++i)
        {
            double acc = 0.0;
            for (int c = 0; c < channels; ++c)
            {
                acc += cachedSamples[static_cast<usize>(i * channels + c)];
            }
            mono[static_cast<usize>(i)] = static_cast<float>(acc / channels);
        }

        if (static_cast<usize>(frames) <= maxPoints)
        {
            return mono;
        }

        Vector<float> downsampled;
        downsampled.resize(maxPoints);
        for (usize i = 0; i < maxPoints; ++i)
        {
            int64 frame = (i * frames) / maxPoints;
            downsampled[i] = mono[static_cast<usize>(frame)];
        }

        return downsampled;
    }
}
