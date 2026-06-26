#include "ExtensionsViewModule.hpp"
#include "ExtensionsView.hpp"

#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/UI/KeybindingProvider.hpp"
#include "Mosaic/UI/ViewProvider.hpp"

namespace Mosaic
{
    bool ExtensionsViewModule::initialize()
    {
        MOSAIC_REQUIRE_SERVICE(providerService, ProviderService);

        UI::ToolViewInfo viewInfo{
            .id = "tool.extensions",
            .title = "Extensions",
            .icon = "🧩",
            .description = "Extension manager",
            .createView = []()
            {
                auto* extensionService = MOSAIC_SERVICE(ExtensionService);
                auto* settingsService = MOSAIC_SERVICE(SettingsService);
                return std::make_unique<UI::ExtensionsView>(extensionService, settingsService);
            },
        };

        providerService.registerProvider<UI::ViewProvider>(this, viewInfo);

        UI::KeybindingInfo keybinding{"views." + viewInfo.id, {UI::KeyCode::F10}, "Show extensions"};
        providerService.registerProvider<UI::KeybindingProvider>(this, keybinding);
        return true;
    }

    void ExtensionsViewModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::ExtensionsViewModule, ExtensionsViewModule)
