#include "Mosaic/Builtins/Data/Palette.hpp"

namespace Mosaic::Data
{
    MOSAIC_ENUM_TYPE(PaletteFormat);
    MOSAIC_ENUM_VALUE(PaletteFormat, Unknown);
    MOSAIC_ENUM_VALUE(PaletteFormat, RGB8);
    MOSAIC_ENUM_VALUE(PaletteFormat, RGBA8);

    MOSAIC_ENUM_TYPE(ColorSpace);
    MOSAIC_ENUM_VALUE(ColorSpace, Unknown);
    MOSAIC_ENUM_VALUE(ColorSpace, sRGB);
    MOSAIC_ENUM_VALUE(ColorSpace, AdobeRGB);
    MOSAIC_ENUM_VALUE(ColorSpace, ProPhotoRGB);
    MOSAIC_ENUM_VALUE(ColorSpace, Rec709);
    MOSAIC_ENUM_VALUE(ColorSpace, Rec2020);
    MOSAIC_ENUM_VALUE(ColorSpace, DisplayP3);
    MOSAIC_ENUM_VALUE(ColorSpace, ACEScg);
}

MOSAIC_REGISTER_ENUM_TYPE(Mosaic::Data::PaletteFormat)
MOSAIC_REGISTER_ENUM_TYPE(Mosaic::Data::ColorSpace)

