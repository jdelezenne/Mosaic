#include "SystemMonitorModule.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/KeybindingProvider.hpp"
#include "Mosaic/UI/ViewProvider.hpp"
#include "SystemMonitorView.hpp"

namespace Mosaic
{
    bool SystemMonitorModule::initialize()
    {
        MOSAIC_WITH_REQUIRE_SERVICE(
            ProviderService,
            UI::ToolViewInfo viewInfo{
                .id = "tool.systemMonitor",
                .title = "System Monitor",
                .icon = "📊",
                .description = "Monitor running processes",
                .createView = []()
                {
                    return std::make_unique<SystemMonitorView>();
                }};

            service->registerProvider<UI::ViewProvider>(this, viewInfo);
            ;);
        return true;
    }

    void SystemMonitorModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::SystemMonitorModule, SystemMonitorModule)
