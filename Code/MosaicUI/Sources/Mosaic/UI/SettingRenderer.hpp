#pragma once

#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/Extensions/Extension.hpp"
#include "Mosaic/Services/SettingsService.hpp"

namespace Mosaic::UI
{
    /// @brief Reusable utility for rendering individual settings controls
    class SettingRenderer
    {
    public:
        /// @brief Render a single setting control
        /// @param setting The setting definition to render
        /// @param settingPath The full path to the setting (e.g., "Mosaic.UI.AmbientVisual/matrixrain.fontSize")
        /// @param settingsService The settings service to read/write values
        /// @return true if the setting value was changed by the user
        static bool renderSetting(
            SettingDefinition const& setting,
            String const& settingPath,
            SettingsService* settingsService);
    };
}
