#pragma once

#include "Mosaic/Builtins/Data/Palette.hpp"
#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Data/PaletteDecoder.hpp"

namespace Mosaic::Palettes
{
    class WindowsPalDecoder final : public PaletteDecoder
    {
    private:
        UniquePtr<Data::Palette> palette;

    public:
        Data::Palette const* getPalette() const override
        {
            return palette.get();
        }

        ErrorResult<Data::DecoderError> decode() override;
    };
}
