#include "Mosaic/UI/SettingsRendererRegistry.hpp"

#include <utility>

namespace Mosaic
{
    SettingsRendererRegistry& SettingsRendererRegistry::get()
    {
        static SettingsRendererRegistry instance;
        return instance;
    }

    SettingsRendererRegistry::~SettingsRendererRegistry()
    {
        renderers.removeAll();
    }

    void SettingsRendererRegistry::registerRenderer(String const& id, SettingRenderFunction const& function)
    {
        if (id.isEmpty() || !function)
        {
            return;
        }

        renderers[id] = function;
    }

    void SettingsRendererRegistry::unregisterRenderer(String const& id)
    {
        if (id.isEmpty())
        {
            return;
        }

        renderers.remove(id);
    }

    bool SettingsRendererRegistry::hasRenderer(String const& id) const
    {
        return renderers.find(id) != renderers.end();
    }

    bool SettingsRendererRegistry::render(String const& id, SettingDefinition const& definition, SettingRenderContext const& context) const
    {
        auto iter = renderers.find(id);
        if (iter == renderers.end())
        {
            return false;
        }

        return iter->second(definition, context);
    }
}
