#include "TtsView.hpp"

#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/ViewService.hpp"

namespace Mosaic
{
    bool TTSView::initialize()
    {
        bool result = settings.initialize();

        settings.setProviderRemovedCallback([this]()
                                            {
                                                stopPlayback();
                                            });

        return result;
    }

    void TTSView::finalize()
    {
        settings.finalize();
    }

    void TTSView::renderToolBar()
    {
        ImVec2 availableSize = ImGui::getContentSize();

        bool canOperate = settings.hasValidConfiguration();

        // Do not reset playback state based on provider polling; rely on callbacks

        // Play button
        if (playbackState == TTSPlaybackState::PlayingPreview)
        {
            if (ImGui::button("⏹ Stop", ImVec2(120, 0)))
            {
                handleStopButton();
            }
        }
        else
        {
            if (!canOperate || playbackState == TTSPlaybackState::PlayingGenerated)
            {
                ImGui::beginDisabled();
            }

            if (ImGui::button("▶ Play", ImVec2(120, 0)))
            {
                handlePlayButton();
            }

            if (!canOperate || playbackState == TTSPlaybackState::PlayingGenerated)
            {
                ImGui::endDisabled();
            }
        }

        ImGui::sameLine();

        // Generate button
        if (playbackState == TTSPlaybackState::PlayingGenerated)
        {
            if (ImGui::button("⏹ Stop", ImVec2(120, 0)))
            {
                handleStopButton();
            }
        }
        else
        {
            if (!canOperate || playbackState == TTSPlaybackState::PlayingPreview)
            {
                ImGui::beginDisabled();
            }

            if (ImGui::button("🎵 Generate", ImVec2(120, 0)))
            {
                handleGenerateButton();
            }

            if (!canOperate || playbackState == TTSPlaybackState::PlayingPreview)
            {
                ImGui::endDisabled();
            }
        }

        float buttonsWidth = 120 + 120 + ImGui::getStyle().ItemSpacing.x;
        float settingsWidth = 100.0f;
        float spacing = availableSize.x - buttonsWidth - settingsWidth;

        if (spacing > 0)
        {
            ImGui::sameLine(0, spacing);
        }
        else
        {
            ImGui::sameLine();
        }

        if (ImGui::button("⚙ Settings", ImVec2(settingsWidth, 0)))
        {
            openSettings();
        }

        if (!canOperate)
        {
            ImGui::textDisabled("Configure settings below to enable TTS");
        }
    }

    void TTSView::renderContent()
    {
        settings.renderSettings();
    }

    void TTSView::handlePlayButton()
    {
        if (!settings.hasValidConfiguration())
        {
            return;
        }

        // Apply current UI settings to storage before playing
        settings.saveSettings();

        TtsProvider* tts = settings.getSelectedProvider();
        if (!tts)
        {
            return;
        }

        playbackState = TTSPlaybackState::PlayingPreview;
        TtsSynthesisParameters parameters = settings.getParameters();

        // Set up completion callback to reset button state
        tts->setPlaybackCompletionCallback([this]()
                                           {
                                               playbackState = TTSPlaybackState::Stopped;
                                           });

        // All providers now handle their own playback
        if (!tts->play(settings.getInputText(), parameters))
        {
            playbackState = TTSPlaybackState::Stopped;
        }
    }

    void TTSView::handleGenerateButton()
    {
        if (!settings.hasValidConfiguration())
        {
            return;
        }

        // Apply current UI settings to storage before generating
        settings.saveSettings();

        TtsProvider* tts = settings.getSelectedProvider();
        if (!tts)
        {
            return;
        }

        playbackState = TTSPlaybackState::PlayingGenerated;
        TtsSynthesisParameters parameters = settings.getParameters();

        // Set up completion callback to reset button state
        tts->setPlaybackCompletionCallback([this]()
                                           {
                                               playbackState = TTSPlaybackState::Stopped;
                                           });

        // All providers now handle their own playback
        if (!tts->play(settings.getInputText(), parameters))
        {
            playbackState = TTSPlaybackState::Stopped;
        }
    }

    void TTSView::handleStopButton()
    {
        TtsProvider* tts = settings.getSelectedProvider();
        if (tts)
        {
            tts->setPlaybackCompletionCallback(nullptr);
            tts->stopPlay();
        }

        playbackState = TTSPlaybackState::Stopped;
    }

    void TTSView::stopPlayback()
    {
        playbackState = TTSPlaybackState::Stopped;

        TtsProvider* tts = settings.getSelectedProvider();
        if (tts)
        {
            tts->stopPlay();
        }

        MOSAIC_LOG_DEBUG("TTSView", "Updated UI state due to provider removal");
    }

    void TTSView::openSettings()
    {
        MOSAIC_WITH_SERVICE(UI::ViewService, {
            service->openViewWith("tool.settings", "Mosaic.TTS");
        });
    }
}
