#include "Mosaic/UI/SettingsRendererProvider.hpp"

#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/UI/SettingsRendererRegistry.hpp"

namespace Mosaic::UI
{
    void SettingsRendererProvider::registerContributions()
    {
        auto& registry = SettingsRendererRegistry::get();
        for (auto const& info : renderers)
        {
            if (!info.id.isEmpty() && info.function)
            {
                registry.registerRenderer(info.id, info.function);
            }
        }

        MOSAIC_LOG_DEBUG("SettingsRendererProvider", "Registered {} settings renderers", renderers.getCount());
    }

    void SettingsRendererProvider::unregisterContributions()
    {
        auto& registry = SettingsRendererRegistry::get();
        for (auto const& info : renderers)
        {
            if (!info.id.isEmpty())
            {
                registry.unregisterRenderer(info.id);
            }
        }
    }
}
