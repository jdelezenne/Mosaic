#include "Mosaic/UI/KeybindingProvider.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

namespace Mosaic::UI
{
    KeybindingProvider::KeybindingProvider(Vector<KeybindingInfo> keybindings)
        : keybindings(std::move(keybindings))
    {
    }

    KeybindingProvider::KeybindingProvider(KeybindingInfo keybinding)
        : keybindings{std::move(keybinding)}
    {
    }

    void KeybindingProvider::registerContributions()
    {
        auto* keybindingService = MOSAIC_SERVICE(KeybindingService);
        if (keybindingService == nullptr)
        {
            return;
        }

        // Register each keybinding with the service
        for (auto const& keybindingInfo : keybindings)
        {
            keybindingService->registerKeybinding(keybindingInfo.commandId, keybindingInfo.binding, keybindingInfo.source);

            MOSAIC_LOG_DEBUG("KeybindingProvider", "Registered keybinding: {} -> {} {} (source: {})", keybindingInfo.commandId, static_cast<int>(keybindingInfo.binding.key), keybindingInfo.binding.mods, keybindingInfo.source);
        }
    }

    void KeybindingProvider::unregisterContributions()
    {
        auto* keybindingService = MOSAIC_SERVICE(KeybindingService);
        if (keybindingService == nullptr)
        {
            return;
        }

        // Unregister each keybinding from the service
        for (auto const& keybindingInfo : keybindings)
        {
            keybindingService->removeBinding(keybindingInfo.commandId);

            MOSAIC_LOG_DEBUG("KeybindingProvider", "Unregistered keybinding: {}", keybindingInfo.commandId);
        }
    }

    Vector<KeybindingInfo> const& KeybindingProvider::getKeybindings() const
    {
        return keybindings;
    }
}
