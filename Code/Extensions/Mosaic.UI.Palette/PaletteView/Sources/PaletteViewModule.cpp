#include "PaletteViewModule.hpp"
#include "PalettePreviewPanel.hpp"
#include "PaletteView.hpp"

#include "Mosaic/Builtins/Data/Palette.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/PreviewProvider.hpp"
#include "Mosaic/UI/ViewProvider.hpp"

namespace Mosaic
{
    bool PaletteViewModule::initialize()
    {
        MOSAIC_REQUIRE_SERVICE(providerService, ProviderService);

        UI::DocumentViewInfo viewInfo{
            .id = "ui.palette",
            .title = "Palette",
            .icon = "🎨",
            .description = "Palette viewer with color inspection",
            .supportedTypes = {MOSAIC_TYPE_ID(Data::Palette)},
            .createView = []()
            {
                return std::make_unique<PaletteView>();
            },
        };

        UI::PreviewProviderInfo previewInfo{
            .id = "preview.palette",
            .supportedTypes = {MOSAIC_TYPE_ID(Data::Palette)},
            .create = []()
            {
                return std::make_unique<UI::PalettePreviewPanel>();
            },
        };

        providerService.registerProvider<UI::ViewProvider>(this, viewInfo);
        providerService.registerProvider<UI::PreviewProvider>(this, previewInfo);
        return true;
    }

    void PaletteViewModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::PaletteViewModule, PaletteView)

