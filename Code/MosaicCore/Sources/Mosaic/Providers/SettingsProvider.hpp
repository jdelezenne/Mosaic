#pragma once

#include "Mosaic/Extensions/Extension.hpp"
#include "Mosaic/Providers/Provider.hpp"

#include "Mosaic/Core/Foundation.hpp"

namespace Mosaic
{
    /// @brief Provider that contributes settings categories to the extension system
    /// Created by extension modules with SettingsCategory structures
    class SettingsProvider final : public Provider
    {
    private:
        Vector<SettingsCategory> categories;

    public:
        /// @brief Create a settings provider with settings categories
        explicit SettingsProvider(Vector<SettingsCategory> categories);

        void registerContributions() override;
        void unregisterContributions() override;
    };
}
