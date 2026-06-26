#include "ImageViewModule.hpp"

#include "ImageView.hpp"

#include "ImagePreviewPanel.hpp"
#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/ImageCache.hpp"
#include "Mosaic/UI/PreviewProvider.hpp"
#include "Mosaic/UI/ViewProvider.hpp"

namespace Mosaic
{
    bool ImageViewModule::initialize()
    {
        MOSAIC_REQUIRE_SERVICE(providerService, ProviderService);

        UI::DocumentViewInfo viewInfo{
            .id = "document.image",
            .title = "Image",
            .icon = "🖼️",
            .description = "View images",
            .supportedTypes = {MOSAIC_TYPE_ID(Data::Image)},
            .createView = []()
            {
                return std::unique_ptr<UI::View>(std::make_unique<ImageView>());
            },
        };

        UI::PreviewProviderInfo previewInfo{
            .id = "preview.image",
            .supportedTypes = {MOSAIC_TYPE_ID(Data::Image)},
            .create = []()
            {
                return std::make_unique<UI::ImagePreviewPanel>();
            },
        };

        providerService.registerProvider<UI::ViewProvider>(this, viewInfo);
        providerService.registerProvider<UI::PreviewProvider>(this, previewInfo);
        return true;
    }

    void ImageViewModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::ImageViewModule, ImageViewModule)
