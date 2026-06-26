#pragma once

#include "KeybindingsPanel.hpp"

#include "Mosaic/UI/SearchBox.hpp"
#include "Mosaic/UI/ToolView.hpp"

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
    class KeybindingService;

    class KeybindingsView final : public ToolView
    {
    private:
        KeybindingService* keybindingService = nullptr;

        KeybindingsPanel keybindingsPanel;

    public:
        KeybindingsView();
        ~KeybindingsView() override = default;

        bool initialize() override;
        void finalize() override;
        protected:
        void renderContent() override;
        void renderToolBar() override;

    private:
    };
}
