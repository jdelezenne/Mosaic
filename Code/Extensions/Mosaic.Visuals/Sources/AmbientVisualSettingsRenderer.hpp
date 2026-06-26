#pragma once

#include "Mosaic/Extensions/Extension.hpp"
#include "Mosaic/UI/SettingsRendererRegistry.hpp"

namespace Mosaic::UI
{
    /// @brief Custom settings renderer for workspace effects
    class AmbientVisualSettingsRenderer final
    {
    public:
        /// @brief Custom renderer for workspace effect mode dropdown
        static bool renderAmbientVisualMode([[maybe_unused]] SettingDefinition const& setting, SettingRenderContext const& context);

        /// @brief Custom renderer for workspace effect selection
        static bool renderAmbientVisualSelection([[maybe_unused]] SettingDefinition const& setting, SettingRenderContext const& context);

    private:
        /// @brief Render effect-specific settings for the selected effect
        static void renderEffectSettings(String const& effectTypeName, SettingsService* settingsService, [[maybe_unused]] bool effectChanged);
    };
}
