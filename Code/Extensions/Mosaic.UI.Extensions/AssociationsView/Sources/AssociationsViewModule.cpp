#include "AssociationsViewModule.hpp"
#include "AssociationsView.hpp"

#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/UI/KeybindingProvider.hpp"
#include "Mosaic/UI/ViewProvider.hpp"

namespace Mosaic
{
    bool AssociationsViewModule::initialize()
    {
        MOSAIC_REQUIRE_SERVICE(providerService, ProviderService);

        UI::ToolViewInfo viewInfo{
            .id = "tool.associations",
            .title = "Associations",
            .icon = "🔗",
            .description = "Manage default decoders per extension",
            .createView = []()
            {
                auto* settingsService = MOSAIC_SERVICE(SettingsService);
                auto* dataService = MOSAIC_SERVICE(Data::DataService);
                return std::make_unique<UI::AssociationsView>(settingsService, dataService);
            }};
        providerService.registerProvider<UI::ViewProvider>(this, viewInfo);

        UI::KeybindingInfo keybinding{"views." + viewInfo.id, {UI::KeyCode::F11}, "Show associations"};
        providerService.registerProvider<UI::KeybindingProvider>(this, keybinding);
        return true;
    }

    void AssociationsViewModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::AssociationsViewModule, AssociationsViewModule)
