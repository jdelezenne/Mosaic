#include "NavigationViewModule.hpp"
#include "NavigationView.hpp"

#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/UI/KeybindingProvider.hpp"
#include "Mosaic/UI/ViewProvider.hpp"

namespace Mosaic
{
    bool NavigationViewModule::initialize()
    {
        MOSAIC_REQUIRE_SERVICE(providerService, ProviderService);

        UI::ToolViewInfo viewInfo{
            .id = "tool.navigation",
            .title = "Navigation",
            .icon = "🧭",
            .description = "Browse file system and favorites",
            .closeAction = UI::CloseAction::Hide,
            .allowMultipleInstances = false,
            .createView = []()
            {
                return Mosaic::makeUnique<NavigationView>();
            }};

        auto viewProvider = Mosaic::makeUnique<UI::ViewProvider>(viewInfo);
        providerService.registerProvider(this, std::move(viewProvider));

        UI::KeybindingInfo keybinding{"views." + viewInfo.id, {UI::KeyCode::F1}, "Show Navigation"};
        providerService.registerProvider<UI::KeybindingProvider>(this, keybinding);

        return true;
    }

    void NavigationViewModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::NavigationViewModule, NavigationViewModule)
