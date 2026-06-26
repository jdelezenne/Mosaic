#include "ArchiveViewModule.hpp"
#include "ArchiveView.hpp"
#include "ArchivePreviewPanel.hpp"

#include "Mosaic/Builtins/Data/Archive.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/PreviewProvider.hpp"
#include "Mosaic/UI/ViewProvider.hpp"

namespace Mosaic
{
    bool ArchiveViewModule::initialize()
    {
        MOSAIC_REQUIRE_SERVICE(providerService, ProviderService);

        UI::DocumentViewInfo viewInfo{
            .id = "document.archive",
            .title = "Archive",
            .icon = "🗜️",
            .description = "Browse archives",
            .supportedTypes = {MOSAIC_TYPE_ID(Mosaic::Data::Archive)},
            .createView = []()
            {
                return std::unique_ptr<UI::View>(std::make_unique<ArchiveView>());
            },
        };

        providerService.registerProvider<UI::ViewProvider>(this, viewInfo);

        UI::PreviewProviderInfo previewInfo{
            .id = "preview.archive",
            .supportedTypes = {MOSAIC_TYPE_ID(Mosaic::Data::Archive)},
            .create = []()
            {
                return std::make_unique<UI::ArchivePreviewPanel>();
            },
        };

        providerService.registerProvider<UI::PreviewProvider>(this, previewInfo);
        return true;
    }

    void ArchiveViewModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::ArchiveViewModule, ArchiveViewModule)
