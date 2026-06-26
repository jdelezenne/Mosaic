#pragma once

#include "Mosaic/Builtins/Data/Palette.hpp"
#include "Mosaic/UI/PreviewProvider.hpp"

namespace Mosaic::UI
{
    struct PalettePreviewPanel final : public UI::PreviewPanel
    {
    private:
        Data::Palette palette;
        bool loaded = false;

    public:
        ~PalettePreviewPanel() override = default;

        bool load(Data::DataHandle const& handle) override;
        void render(ImVec2 availableSize, UI::PreviewRenderMode renderMode, UI::PreviewBackgroundMode backgroundMode) override;

    private:
        void calculateSquareGridDimensions(usize colorCount, usize& outRows, usize& outCols) const;
    };
}

