#pragma once

#include "Mosaic/Builtins/Data/Palette.hpp"
#include "Mosaic/UI/DocumentView.hpp"
#include "Mosaic/UI/DropdownButton.hpp"
#include "Mosaic/UI/ViewOptionsButton.hpp"

namespace Mosaic
{
    class SystemService;

    class PaletteView final : public UI::DocumentView
    {
    private:
        SystemService& systemService;

        Data::Palette palette;
        bool loaded = false;

        UI::DropdownButton optionsDropdown;
        UI::ViewOptionsButton viewOptionsButton;

        usize selectedColorIndex = 0;
        bool hasSelection = false;

        enum class LayoutMode
        {
            Fixed,
            Fill,
            Square
        };
        LayoutMode layoutMode = LayoutMode::Fill;
        
        float colorSize = 32.0f;
        float defaultColorSize = 32.0f;
        usize colorsPerRow = 16;
        bool showBorders = true;
        Color borderColor = Color(128, 128, 128, 255);
        Color selectionBorderColor = Color(255, 255, 0, 255);

        bool mouseOverPalette = false;
        usize hoveredColorIndex = 0;
        bool settingsLoaded = false;

    public:
        PaletteView();
        ~PaletteView() override;

        bool load() override;
        void onActivate() override;

    protected:
        void renderToolBar() override;
        void renderContent() override;
        void renderStatusBar() override;

    private:
        void loadPalette();
        void loadSettings();
        void renderPaletteGrid();
        void renderColorSwatch(usize index, Color const& color, ImVec2 const& pos, ImVec2 const& size);
        void renderOptionsMenu();
        
        usize calculateColorsPerRow(float availableWidth) const;
        ImVec2 calculateSwatchSize() const;
        
        void zoomIn();
        void zoomOut();
        void resetZoom();
        
        void selectColor(usize index);
        void copyColorToClipboard(Color const& color);
        
        String formatColorRGB(Color const& color) const;
        String formatColorRGBA(Color const& color) const;
        String formatColorHex(Color const& color) const;
    };
}
