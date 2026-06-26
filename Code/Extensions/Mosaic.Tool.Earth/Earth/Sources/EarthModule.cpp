#include "EarthModule.hpp"
#include "EarthView.hpp"

#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/ViewProvider.hpp"

namespace Mosaic
{
    bool EarthModule::initialize()
    {
        MOSAIC_WITH_REQUIRE_SERVICE(ProviderService,
                                    UI::ToolViewInfo earthViewInfo{
                                        .id = "tool.earth",
                                        .title = "Earth",
                                        .icon = "🌍",
                                        .description = "3D Earth globe with texture mapping",
                                        .createView = []() -> std::unique_ptr<UI::View>
                                        {
                                            return std::make_unique<EarthView>();
                                        }};

                                    service->registerProvider<UI::ViewProvider>(this, earthViewInfo););
        return true;
    }

    void EarthModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::EarthModule, EarthModule)
