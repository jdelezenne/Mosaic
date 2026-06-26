#include "AudioViewModule.hpp"

#include "AudioPreviewPanel.hpp"
#include "AudioView.hpp"

#include "Mosaic/Builtins/Data/Audio.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/PreviewProvider.hpp"
#include "Mosaic/UI/ViewProvider.hpp"

namespace Mosaic
{
    bool AudioViewModule::initialize()
    {
        MOSAIC_REQUIRE_SERVICE(providerService, ProviderService);

        UI::DocumentViewInfo viewInfo{
            .id = "document.audio",
            .title = "Audio",
            .icon = "🔊",
            .description = "Play and visualize audio files with waveform, spectrum analyzer, and playback controls",
            .supportedTypes = {MOSAIC_TYPE_ID(Data::Audio)},
            .createView = []()
            {
                return std::unique_ptr<UI::View>(std::make_unique<AudioView>());
            },
        };

        UI::PreviewProviderInfo previewInfo{
            .id = "preview.audio",
            .supportedTypes = {MOSAIC_TYPE_ID(Data::Audio)},
            .create = []()
            {
                return std::make_unique<UI::AudioPreviewPanel>();
            },
        };

        providerService.registerProvider<UI::ViewProvider>(this, viewInfo);
        providerService.registerProvider<UI::PreviewProvider>(this, previewInfo);
        return true;
    }

    void AudioViewModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::AudioViewModule, AudioViewModule)

