#include "ConsoleModule.hpp"

#include "ConsoleView.hpp"

#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/ViewProvider.hpp"

namespace Mosaic
{
    bool ConsoleModule::initialize()
    {
        MOSAIC_REQUIRE_SERVICE(providerService, ProviderService);

        UI::ToolViewInfo viewInfo{
            .id = "tool.console",
            .title = "Console",
            .icon = "⚡",
            .description = "Interactive command console for Mosaic commands and settings",
            .createView = []()
            {
                return std::make_unique<ConsoleView>();
            },
        };

        providerService.registerProvider<UI::ViewProvider>(this, viewInfo);
        return true;
    }

    void ConsoleModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::ConsoleModule, ConsoleModule)
