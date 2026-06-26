#include "SpotifyModule.hpp"
#include "SpotifyView.hpp"

#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/ViewProvider.hpp"

namespace Mosaic::Spotify
{
    bool SpotifyModule::initialize()
    {
        MOSAIC_WITH_REQUIRE_SERVICE(
            ProviderService,
            UI::ToolViewInfo viewInfo{
                .id = "service.spotify",
                .title = "Spotify",
                .icon = "$(device-camera)",
                .description = "Connect to Spotify",
                .createView = []()
                {
                    return std::make_unique<SpotifyView>();
                }};

            service->registerProvider<UI::ViewProvider>(this, viewInfo);

        );

        return true;
    }

    void SpotifyModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::Spotify::SpotifyModule, SpotifyModule)
