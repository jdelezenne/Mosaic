#include "TerminalModule.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/KeybindingProvider.hpp"
#include "Mosaic/UI/ViewProvider.hpp"
#include "TerminalView.hpp"

namespace Mosaic
{
    bool TerminalModule::initialize()
    {
        MOSAIC_WITH_REQUIRE_SERVICE(
            ProviderService,
            UI::ToolViewInfo viewInfo{
                .id = "tool.terminal",
                .title = "Terminal",
                .icon = "💻",
                .description = "System terminal with command execution",
                .createView = []()
        {
            return std::make_unique<TerminalView>();
        }};

            service->registerProvider<UI::ViewProvider>(this, viewInfo);
            ;);
        return true;
    }

    void TerminalModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::TerminalModule, TerminalModule)
