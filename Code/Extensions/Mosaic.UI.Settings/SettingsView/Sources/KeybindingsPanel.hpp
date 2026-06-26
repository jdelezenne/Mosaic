#pragma once

#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/KeybindingService.hpp"
#include "Mosaic/UI/SearchBox.hpp"

namespace Mosaic
{
    class SettingsService;
}

namespace Mosaic
{
    class CommandService;
}

namespace Mosaic::UI
{
    class KeybindingsPanel final
    {
    private:
        SettingsService* settingsService = nullptr;
        CommandService* commandService = nullptr;
        KeybindingService* keybindings = nullptr;

        UI::SearchBox keybindingSearchBox;

        String keybindingSearchQuery;
        bool keybindingGroupedMode = false;

    public:
        void initialize();
        void finalize();

        void render();

        UI::SearchBox* getSearchBox()
        {
            return &keybindingSearchBox;
        }
    };
}
