#pragma once

#include "Mosaic/UI/Common.hpp"
#include "Mosaic/UI/SearchBox.hpp"

namespace Mosaic
{
    class SettingsService;
}

namespace Mosaic::UI
{
    class KeybindingService;

    class CommandPalette final
    {
    private:
        UI::SearchBox overlaySearchBox;

        // State
        String commandSearchText;
        int commandSearchSelectedIndex = 0;
        bool commandInputFocusPending = false;
        bool commandPopupPending = false;
        ImVec2 commandPopupPos = ImVec2(0, 0);
        float commandPopupWidth = 0.0f;
        bool showCommandOverlay = false;
        bool justOpened = false;  // Prevent closing on the same frame as opening

    public:
        CommandPalette() = default;
        ~CommandPalette() = default;

        // State management
        void open();
        void close();
        bool isOpen() const;

        void setAnchorPosition(ImVec2 const& pos, float width);

        // Rendering
        void renderBar();
        void renderOverlay();

    private:
        // Helper methods for settings
        String getPositionSetting() const;
        int getMaxItemsSetting() const;
    };
}
