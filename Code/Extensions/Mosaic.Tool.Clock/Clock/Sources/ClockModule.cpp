#include "ClockModule.hpp"
#include "ClockView.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/KeybindingProvider.hpp"
#include "Mosaic/UI/ViewProvider.hpp"

namespace Mosaic
{
    bool ClockModule::initialize()
    {
        MOSAIC_WITH_REQUIRE_SERVICE(
            ProviderService,
            UI::ToolViewInfo viewInfo{
                .id = "tool.clock",
                .title = "Clock",
                .icon = "🕐",
                .description = "Visual analog clock showing current time",
                .createView = []()
        {
            return std::make_unique<ClockView>();
        }};

            service->registerProvider<UI::ViewProvider>(this, viewInfo);
            ;);
        return true;
    }

    void ClockModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::ClockModule, ClockModule)
