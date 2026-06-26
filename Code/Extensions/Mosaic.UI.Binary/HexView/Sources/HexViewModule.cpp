#include "HexViewModule.hpp"
#include "HexView.hpp"

#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/ViewProvider.hpp"

namespace Mosaic
{
    bool HexViewModule::initialize()
    {
        MOSAIC_REQUIRE_SERVICE(providerService, ProviderService);

        UI::DocumentViewInfo viewInfo{
            .id = "document.hex",
            .title = "Hex",
            .icon = "$(file-binary)",
            .description = "View binary files in hexadecimal",
            .createView = []()
            {
                return std::unique_ptr<UI::View>(std::make_unique<HexView>());
            }};

        providerService.registerProvider<UI::ViewProvider>(this, viewInfo);
        return true;
    }

    void HexViewModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::HexViewModule, HexViewModule)
