#include "TypesViewModule.hpp"
#include "TypesView.hpp"

#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/KeybindingProvider.hpp"
#include "Mosaic/UI/ViewProvider.hpp"

namespace Mosaic
{
    bool TypesViewModule::initialize()
    {
        MOSAIC_REQUIRE_SERVICE(providerService, ProviderService);

        UI::ToolViewInfo viewInfo{
            .id = "tool.types",
            .title = "Types",
            .icon = "$(type-hierarchy)",
            .description = "Type registry viewer showing registered types and their relationships",
            .createView = []()
            {
                return std::make_unique<TypesView>();
            },
        };

        providerService.registerProvider<UI::ViewProvider>(this, viewInfo);

        UI::KeybindingInfo keybinding{"views." + viewInfo.id, {UI::KeyCode::F8}, "Show types", "Types"};
        providerService.registerProvider<UI::KeybindingProvider>(this, keybinding);
        return true;
    }

    void TypesViewModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::TypesViewModule, TypesViewModule)
