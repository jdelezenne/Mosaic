#include "LogViewModule.hpp"
#include "LogView.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/KeybindingProvider.hpp"
#include "Mosaic/UI/ViewProvider.hpp"

namespace Mosaic
{
    bool LogViewModule::initialize()
    {
        MOSAIC_REQUIRE_SERVICE(providerService, ProviderService);

        UI::ToolViewInfo viewInfo{
            .id = "tool.outputLog",
            .title = "Output Log",
            .icon = "📋",
            .description = "View application output logs and debug information",
            .createView = []()
            {
                return std::make_unique<LogView>();
            }};
        providerService.registerProvider<UI::ViewProvider>(this, viewInfo);

        UI::KeybindingInfo keybinding{"views." + viewInfo.id, {UI::KeyCode::F12}, "Show output log"};
        providerService.registerProvider<UI::KeybindingProvider>(this, keybinding);
        return true;
    }

    void LogViewModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::LogViewModule, LogViewModule)
