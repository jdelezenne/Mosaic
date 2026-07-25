#pragma once

#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Providers/Provider.hpp"
#include "Mosaic/UI/SettingsRendererRegistry.hpp"

namespace Mosaic::UI
{
    struct SettingsRendererInfo final
    {
        String id;
        SettingRenderFunction function;
    };

    class SettingsRendererProvider final : public Provider
    {
    private:
        Vector<SettingsRendererInfo> renderers;

    public:
        explicit SettingsRendererProvider(Vector<SettingsRendererInfo> renderers)
            : renderers(std::move(renderers))
        {
        }

        void registerContributions() override;
        void unregisterContributions() override;
    };
}
