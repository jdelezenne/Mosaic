#include "VideoViewModule.hpp"
#include "VideoView.hpp"

#include "Mosaic/Builtins/Data/Video.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/ViewProvider.hpp"

namespace Mosaic
{
    bool VideoViewModule::initialize()
    {
        MOSAIC_REQUIRE_SERVICE(providerService, ProviderService);

        UI::DocumentViewInfo viewInfo{
            .id = "document.video",
            .title = "Video",
            .icon = "$(device-camera-video)",
            .description = "Play videos",
            .supportedTypes = {MOSAIC_TYPE_ID(Data::Video)},
            .createView = []()
            {
                return std::unique_ptr<UI::View>(std::make_unique<VideoView>());
            },
        };

        providerService.registerProvider<UI::ViewProvider>(this, viewInfo);
        return true;
    }

    void VideoViewModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::VideoViewModule, VideoViewModule)
