#include "MarketplaceModule.hpp"
#include "MarketplaceView.hpp"

#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/KeybindingProvider.hpp"
#include "Mosaic/UI/ViewProvider.hpp"

namespace Mosaic
{
    bool MarketplaceModule::initialize()
    {
        MOSAIC_REQUIRE_SERVICE(providerService, ProviderService);

        UI::ToolViewInfo viewInfo{
            .id = "tool.marketplace",
            .title = "Marketplace",
            .icon = "🏪",
            .description = "Browse and install extensions from marketplace",
            .createView = []()
            {
                return std::make_unique<MarketplaceView>();
            }};
        providerService.registerProvider<UI::ViewProvider>(this, viewInfo);

        UI::KeybindingInfo keybinding{"views." + viewInfo.id, {UI::KeyCode::F9}, "Show marketplace"};
        providerService.registerProvider<UI::KeybindingProvider>(this, keybinding);
        return true;
    }

    void MarketplaceModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::MarketplaceModule, MarketplaceModule)
