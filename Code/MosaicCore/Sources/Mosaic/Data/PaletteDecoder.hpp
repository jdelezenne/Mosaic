#pragma once

#include "Mosaic/Builtins/Data/Palette.hpp"
#include "Mosaic/Data/Decoder.hpp"

namespace Mosaic
{
    class PaletteDecoder : public Data::Decoder
    {
    public:
        virtual ~PaletteDecoder() = default;

        TypeId getTypeId() const override
        {
            return MOSAIC_TYPE_ID(Data::Palette);
        }

        void const* getData() const override
        {
            return getPalette();
        }

        virtual Data::Palette const* getPalette() const = 0;
    };
}
