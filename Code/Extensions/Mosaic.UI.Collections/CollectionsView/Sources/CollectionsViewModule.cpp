#include "CollectionsViewModule.hpp"
#include "CollectionsView.hpp"

#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/UI/KeybindingProvider.hpp"
#include "Mosaic/UI/ViewProvider.hpp"

namespace Mosaic
{
    bool CollectionsViewModule::initialize()
    {
        MOSAIC_REQUIRE_SERVICE(providerService, ProviderService);

        UI::ToolViewInfo viewInfo{
            .id = "tool.collections",
            .title = "Collections",
            .icon = "🗃️",
            .description = "Manage Collections and Smart Collections",
            .closeAction = UI::CloseAction::Hide,
            .createView = []()
            {
                return Mosaic::makeUnique<CollectionsView>();
            }};

        auto viewProvider = Mosaic::makeUnique<UI::ViewProvider>(viewInfo);
        providerService.registerProvider(this, std::move(viewProvider));

        UI::KeybindingInfo keybinding{"views." + viewInfo.id, {UI::KeyCode::F7}, "Show Collections"};
        providerService.registerProvider<UI::KeybindingProvider>(this, keybinding);

        return true;
    }

    void CollectionsViewModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::CollectionsViewModule, CollectionsViewModule)
