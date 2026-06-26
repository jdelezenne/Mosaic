#include "EyesModule.hpp"
#include "EyesView.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/ViewProvider.hpp"

namespace Mosaic
{
    bool EyesModule::initialize()
    {
        MOSAIC_WITH_REQUIRE_SERVICE(ProviderService,
                                    UI::ToolViewInfo viewInfo{
                                        .id = "tool.eyes",
                                        .title = "Eyes",
                                        .icon = "👀",
                                        .description = "Animated eyes that follow the mouse cursor",
                                        .createView = []()
        {
            return std::make_unique<EyesView>();
        }};

                                    service->registerProvider<UI::ViewProvider>(this, viewInfo););
        return true;
    }

    void EyesModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::EyesModule, EyesModule)
