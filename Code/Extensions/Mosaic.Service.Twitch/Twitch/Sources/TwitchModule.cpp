#include "TwitchModule.hpp"
#include "TwitchView.hpp"

#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/ViewProvider.hpp"

namespace Mosaic
{
    bool TwitchModule::initialize()
    {
        MOSAIC_WITH_REQUIRE_SERVICE(
            ProviderService,
            UI::ToolViewInfo viewInfo{
                .id = "service.twitch",
                .title = "Twitch",
                .icon = "$(device-camera-video)",
                .description = "Connect to Twitch",
                .createView = []()
                {
                    return std::make_unique<TwitchView>();
                }};

            service->registerProvider<UI::ViewProvider>(this, viewInfo););

        return true;
    }

    void TwitchModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::TwitchModule, TwitchModule)
