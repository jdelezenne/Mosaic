#include "SearchViewModule.hpp"
#include "SearchView.hpp"

#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/KeybindingProvider.hpp"
#include "Mosaic/UI/ViewProvider.hpp"

namespace Mosaic
{
    bool SearchViewModule::initialize()
    {
        MOSAIC_REQUIRE_SERVICE(providerService, ProviderService);

        UI::ToolViewInfo viewInfo{
            .id = "tool.search",
            .title = "Find",
            .icon = "🔎",
            .description = "Search files",
            .closeAction = UI::CloseAction::Hide,
            .createView = []()
            {
                return std::make_unique<SearchView>();
            }};

        auto viewProvider = std::make_unique<UI::ViewProvider>(viewInfo);
        providerService.registerProvider(this, std::move(viewProvider));

        UI::KeybindingInfo keybinding{"views." + viewInfo.id, {UI::KeyCode::F6}, "Show Find"};
        providerService.registerProvider<UI::KeybindingProvider>(this, keybinding);

        return true;
    }

    void SearchViewModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::SearchViewModule, SearchViewModule)
