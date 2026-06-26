#include "FoldersViewModule.hpp"
#include "FoldersView.hpp"

#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/KeybindingProvider.hpp"
#include "Mosaic/UI/ViewProvider.hpp"

namespace Mosaic
{
    bool FoldersViewModule::initialize()
    {
        MOSAIC_REQUIRE_SERVICE(providerService, ProviderService);

        UI::ToolViewInfo viewInfo{
            .id = "view.folders",
            .title = "Folders",
            .icon = "📁",
            .description = "Browse folders tree",
            .closeAction = UI::CloseAction::Hide,
            .allowMultipleInstances = false,
            .createView = []()
            {
                return std::make_unique<FoldersView>();
            }};

        auto viewProvider = std::make_unique<UI::ViewProvider>(viewInfo);
        providerService.registerProvider(this, std::move(viewProvider));

        UI::KeybindingInfo keybinding{"views." + viewInfo.id, {UI::KeyCode::F2}, "Show Folders"};
        providerService.registerProvider<UI::KeybindingProvider>(this, keybinding);

        return true;
    }

    void FoldersViewModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::FoldersViewModule, FoldersViewModule)
