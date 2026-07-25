#pragma once

#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Extensions/Extension.hpp"

#include <functional>
namespace Mosaic
{
    class Application;
    class SettingsService;
    class ExtensionService;

    struct SettingRenderContext
    {
        String const settingPath;
        String const extensionName;
    };

    using SettingRenderFunction = std::function<bool(SettingDefinition const&, SettingRenderContext const&)>;

    class SettingsRendererRegistry final
    {
    private:
        HashMap<String, SettingRenderFunction> renderers;

    public:
        SettingsRendererRegistry() = default;
        ~SettingsRendererRegistry();

        static SettingsRendererRegistry& get();

        void registerRenderer(String const& id, SettingRenderFunction const& function);
        void unregisterRenderer(String const& id);
        bool hasRenderer(String const& id) const;
        bool render(String const& id, SettingDefinition const& definition, SettingRenderContext const& context) const;
    };
}
