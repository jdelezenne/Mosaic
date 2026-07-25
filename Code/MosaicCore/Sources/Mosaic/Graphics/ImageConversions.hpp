#pragma once

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Core/Types.hpp"
#include "Mosaic/Core/Foundation.hpp"

namespace Mosaic::Graphics::ImageConversions
{
    void convertArgbToRgba(uint8 const* src, uint8* dst, int pixelCount);

    void convertBgrToRgb(uint8 const* srcPixels, int srcStride, uint8* dstPixels, int width, int height);

    void convertBgrToRgba(uint8 const* srcPixels, int srcStride, uint8* dstPixels, int width, int height);

    void convertBgraToRgba(uint8 const* srcPixels, int srcStride, uint8* dstPixels, int width, int height);

    void convertRgbaToRgb(uint8 const* srcPixels, int srcStride, uint8* dstPixels, int width, int height);

    void convertRgbToRgba(uint8 const* srcPixels, int srcStride, uint8* dstPixels, int width, int height);

    void convertGrayToRgb(uint8 const* srcPixels, int srcStride, uint8* dstPixels, int width, int height);

    void convertGrayToRgba(uint8 const* srcPixels, int srcStride, uint8* dstPixels, int width, int height);

    void convertGrayAlphaToRgba(uint8 const* srcPixels, int srcStride, uint8* dstPixels, int width, int height);

    void convertGrayAlphaToGray(uint8 const* srcPixels, int srcStride, uint8* dstPixels, int width, int height);

    void convertIndexed8ToRgb(uint8 const* srcPixels, int srcStride, uint8 const* paletteRGBA, uint8* dstPixels, int width, int height);

    void convertIndexed8ToRgba(uint8 const* srcPixels, int srcStride, uint8 const* paletteRGBA, uint8* dstPixels, int width, int height);

    Vector<uint8> convertPixelFormat(uint8 const* srcPixels, int srcStride, int width, int height, Data::PixelFormat srcFormat, Data::PixelFormat dstFormat);

    Vector<uint8> convertPixelFormat(uint8 const* srcPixels, int srcStride, uint8 const* paletteRGBA, int width, int height, Data::PixelFormat srcFormat, Data::PixelFormat dstFormat);
}