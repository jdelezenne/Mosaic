#include "Mosaic/Providers/SettingsProvider.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Extensions/ExtensionService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

namespace Mosaic
{
    SettingsProvider::SettingsProvider(Vector<SettingsCategory> categories)
        : categories(std::move(categories))
    {
    }

    void SettingsProvider::registerContributions()
    {
        auto* extensionService = MOSAIC_SERVICE(ExtensionService);
        if (extensionService == nullptr)
        {
            MOSAIC_LOG_ERROR("SettingsProvider", "ExtensionService not available for registration");
            return;
        }

        for (auto const& category : categories)
        {
            extensionService->registerSettingsCategory(category);
        }

        MOSAIC_LOG_DEBUG("SettingsProvider", "Registered {} settings categories", categories.getCount());
    }

    void SettingsProvider::unregisterContributions()
    {
        auto* extensionService = MOSAIC_SERVICE(ExtensionService);
        if (extensionService == nullptr)
        {
            return;
        }

        for (auto const& category : categories)
        {
            extensionService->unregisterSettingsCategory(category.id);
        }

        MOSAIC_LOG_DEBUG("SettingsProvider", "Unregistered {} settings categories", categories.getCount());
    }
}
