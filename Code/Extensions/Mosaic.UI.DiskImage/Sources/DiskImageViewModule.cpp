#include "DiskImageViewModule.hpp"
#include "DiskImageView.hpp"

#include "Mosaic/Builtins/Data/DiskImage.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/ViewProvider.hpp"

namespace Mosaic
{
    bool DiskImageViewModule::initialize()
    {
        MOSAIC_REQUIRE_SERVICE(providerService, ProviderService);

        UI::DocumentViewInfo viewInfo{
            .id = "document.diskimage",
            .title = "Disk Image",
            .icon = "💿",
            .description = "Browse disk images and tracks",
            .supportedTypes = {MOSAIC_TYPE_ID(Mosaic::Data::DiskImage)},
            .createView = []()
            {
                return std::unique_ptr<UI::View>(std::make_unique<DiskImageView>());
            },
        };

        providerService.registerProvider<UI::ViewProvider>(this, viewInfo);
        return true;
    }

    void DiskImageViewModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::DiskImageViewModule, DiskImageViewModule)
