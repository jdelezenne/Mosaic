#include "Mosaic/Builtins/Data/Image.hpp"

namespace Mosaic::Data
{
    MOSAIC_ENUM_TYPE(PixelFormat);
    MOSAIC_ENUM_VALUE(PixelFormat, Unknown);
    MOSAIC_ENUM_VALUE(PixelFormat, Indexed8);
    MOSAIC_ENUM_VALUE(PixelFormat, RGB8);
    MOSAIC_ENUM_VALUE(PixelFormat, RGBA8);
    MOSAIC_ENUM_VALUE(PixelFormat, BGR8);
    MOSAIC_ENUM_VALUE(PixelFormat, BGRA8);
    MOSAIC_ENUM_VALUE(PixelFormat, Gray8);
    MOSAIC_ENUM_VALUE(PixelFormat, GrayAlpha8);
    MOSAIC_ENUM_VALUE(PixelFormat, Gray16);
    MOSAIC_ENUM_VALUE(PixelFormat, GrayAlpha16);
    MOSAIC_ENUM_VALUE(PixelFormat, RGB16);
    MOSAIC_ENUM_VALUE(PixelFormat, RGBA16);
    MOSAIC_ENUM_VALUE(PixelFormat, BGR16);
    MOSAIC_ENUM_VALUE(PixelFormat, BGRA16);
    MOSAIC_ENUM_VALUE(PixelFormat, RGB32F);
    MOSAIC_ENUM_VALUE(PixelFormat, RGBA32F);
}

MOSAIC_REGISTER_ENUM_TYPE(Mosaic::Data::PixelFormat)
