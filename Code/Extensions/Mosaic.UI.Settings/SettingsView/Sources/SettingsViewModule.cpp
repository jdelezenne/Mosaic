#include "SettingsViewModule.hpp"
#include "KeybindingsView.hpp"
#include "SettingOrder.hpp"
#include "SettingsView.hpp"

#include "Mosaic/Extensions/ExtensionService.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/UI/Common.hpp"
#include "Mosaic/UI/KeybindingProvider.hpp"
#include "Mosaic/UI/ViewProvider.hpp"

namespace Mosaic
{
    bool SettingsViewModule::initialize()
    {
        // Define custom header order for appearance settings
        SettingOrder::setHeaderOrder("appearance", {"Visual Theme", "Ambient Visuals"});

        MOSAIC_REQUIRE_SERVICE(providerService, ProviderService);

        UI::ToolViewInfo settingsInfo{
            .id = "tool.settings",
            .title = "Settings",
            .icon = "⚙️",
            .description = "Application settings",
            .createView = []()
            {
                return std::make_unique<UI::SettingsView>();
            }};
        providerService.registerProvider<UI::ViewProvider>(this, settingsInfo);

        UI::KeybindingInfo settingsKey{"views." + settingsInfo.id, {UI::KeyCode::Comma, UI::PrimaryModifier}, "Show settings", "Settings"};
        providerService.registerProvider<UI::KeybindingProvider>(this, settingsKey);

        UI::ToolViewInfo keybindingsInfo{
            .id = "tool.keybindings",
            .title = "Keyboard Shortcuts",
            .icon = "⌨️",
            .description = "Assign and manage keyboard shortcuts",
            .createView = []()
            {
                return std::make_unique<UI::KeybindingsView>();
            },
        };
        providerService.registerProvider<UI::ViewProvider>(this, keybindingsInfo);

        UI::KeybindingInfo kbKey{"views." + keybindingsInfo.id, {UI::KeyCode::K, UI::PrimaryModifier | Mod::Shift}, "Show keyboard shortcuts", "Settings"};
        providerService.registerProvider<UI::KeybindingProvider>(this, kbKey);
        return true;
    }

    void SettingsViewModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::SettingsViewModule, SettingsViewModule)
