#include "Mosaic/UI/PreviewProvider.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/ViewService.hpp"

namespace Mosaic::UI
{
    void PreviewProvider::registerContributions()
    {
        auto* viewService = MOSAIC_SERVICE(ViewService);
        if (viewService == nullptr)
        {
            return;
        }

        auto& registry = viewService->getRegistry();
        for (auto const& info : previews)
        {
            registry.registerPreviewProvider(info);
        }
    }

    void PreviewProvider::unregisterContributions()
    {
        auto* viewService = MOSAIC_SERVICE(ViewService);
        if (viewService == nullptr)
        {
            return;
        }

        auto& registry = viewService->getRegistry();
        for (auto const& info : previews)
        {
            registry.unregisterPreviewProvider(info.id);
        }
    }
}


