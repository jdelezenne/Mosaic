#include "DetailsViewModule.hpp"
#include "DetailsView.hpp"

#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/KeybindingProvider.hpp"
#include "Mosaic/UI/ViewProvider.hpp"

namespace Mosaic
{
    bool DetailsViewModule::initialize()
    {
        MOSAIC_REQUIRE_SERVICE(providerService, ProviderService);

        UI::ToolViewInfo viewInfo{
            .id = "tool.details",
            .title = "Details",
            .icon = "📰",
            .description = "Show details, metadata and preview for the current selection",
            .createView = []()
            {
                return std::make_unique<DetailsView>();
            },
        };

        providerService.registerProvider<UI::ViewProvider>(this, viewInfo);

        UI::KeybindingInfo keybinding{"views." + viewInfo.id, {UI::KeyCode::F4}, "Show details", "Details"};
        providerService.registerProvider<UI::KeybindingProvider>(this, keybinding);
        return true;
    }

    void DetailsViewModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::DetailsViewModule, DetailsViewModule)
