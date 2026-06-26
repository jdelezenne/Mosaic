#include "SystemInfoModule.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/KeybindingProvider.hpp"
#include "Mosaic/UI/ViewProvider.hpp"
#include "SystemInfoView.hpp"

namespace Mosaic
{
    bool SystemInfoModule::initialize()
    {
        MOSAIC_WITH_REQUIRE_SERVICE(
            ProviderService,
            UI::ToolViewInfo viewInfo{
                .id = "tool.systemInfo",
                .title = "System Information",
                .icon = "🖥️",
                .description = "Inspect hardware, software and network details",
                .createView = []()
        {
            return std::make_unique<SystemInfoView>();
        }};

            service->registerProvider<UI::ViewProvider>(this, viewInfo);
            ;);
        return true;
    }

    void SystemInfoModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::SystemInfoModule, SystemInfoModule)
