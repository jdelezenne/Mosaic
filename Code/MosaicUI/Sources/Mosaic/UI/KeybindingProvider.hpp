#pragma once

#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/Providers/Provider.hpp"
#include "Mosaic/UI/KeybindingService.hpp"

namespace Mosaic::UI
{
    /// @brief Information structure for contributing keybindings
    /// Used to create KeybindingProvider instances that register keybindings with KeybindingService
    struct KeybindingInfo final
    {
        String commandId;
        KeyBinding binding;
        String description;
        String source = "Application";

        MOSAIC_TYPE_INFO(KeybindingInfo)
        MOSAIC_FIELD(commandId)
        MOSAIC_FIELD(binding)
        MOSAIC_FIELD(description)
        MOSAIC_FIELD(source)
    };

    /// @brief Provider that contributes keybindings to the system
    /// Created by extension modules with KeybindingInfo structures
    /// Automatically handles registration and cleanup through the provider lifecycle
    class KeybindingProvider final : public Mosaic::Provider
    {
    private:
        Vector<KeybindingInfo> keybindings;

    public:
        /// @brief Create a keybinding provider with keybinding definitions
        explicit KeybindingProvider(Vector<KeybindingInfo> keybindings);

        /// @brief Create a keybinding provider with keybinding definition
        explicit KeybindingProvider(KeybindingInfo keybinding);

        void registerContributions() override;
        void unregisterContributions() override;

        /// @brief Get all keybindings contributed by this provider
        Vector<KeybindingInfo> const& getKeybindings() const;
    };
}
