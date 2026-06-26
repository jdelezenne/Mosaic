#include "Mosaic/Graphics/ImageConversions.hpp"

namespace Mosaic::Graphics::ImageConversions
{
    void convertArgbToRgba(uint8 const* source, uint8* dest, int count)
    {
        for (int i = 0; i < count; ++i)
        {
            uint8 a = source[i * 4 + 0];
            uint8 r = source[i * 4 + 1];
            uint8 g = source[i * 4 + 2];
            uint8 b = source[i * 4 + 3];

            dest[i * 4 + 0] = r;
            dest[i * 4 + 1] = g;
            dest[i * 4 + 2] = b;
            dest[i * 4 + 3] = a;
        }
    }

    void convertBgrToRgb(uint8 const* srcPixels, int srcStride, uint8* dstPixels, int width, int height)
    {
        for (int y = 0; y < height; ++y)
        {
            uint8 const* srcRow = srcPixels + static_cast<usize>(y) * static_cast<usize>(srcStride);
            uint8* dstRow = dstPixels + static_cast<usize>(y) * static_cast<usize>(width) * 3u;

            for (int x = 0; x < width; ++x)
            {
                usize const si = static_cast<usize>(x) * 3u;
                usize const di = static_cast<usize>(x) * 3u;
                dstRow[di + 0] = srcRow[si + 2];
                dstRow[di + 1] = srcRow[si + 1];
                dstRow[di + 2] = srcRow[si + 0];
            }
        }
    }

    void convertBgrToRgba(uint8 const* srcPixels, int srcStride, uint8* dstPixels, int width, int height)
    {
        for (int y = 0; y < height; ++y)
        {
            uint8 const* srcRow = srcPixels + static_cast<usize>(y) * static_cast<usize>(srcStride);
            uint8* dstRow = dstPixels + static_cast<usize>(y) * static_cast<usize>(width) * 4u;

            for (int x = 0; x < width; ++x)
            {
                usize const si = static_cast<usize>(x) * 3u;
                usize const di = static_cast<usize>(x) * 4u;
                dstRow[di + 0] = srcRow[si + 2];
                dstRow[di + 1] = srcRow[si + 1];
                dstRow[di + 2] = srcRow[si + 0];
                dstRow[di + 3] = 255;
            }
        }
    }

    void convertBgraToRgba(uint8 const* srcPixels, int srcStride, uint8* dstPixels, int width, int height)
    {
        for (int y = 0; y < height; ++y)
        {
            uint8 const* srcRow = srcPixels + static_cast<usize>(y) * static_cast<usize>(srcStride);
            uint8* dstRow = dstPixels + static_cast<usize>(y) * static_cast<usize>(width) * 4u;

            for (int x = 0; x < width; ++x)
            {
                usize const si = static_cast<usize>(x) * 4u;
                usize const di = static_cast<usize>(x) * 4u;
                dstRow[di + 0] = srcRow[si + 2];
                dstRow[di + 1] = srcRow[si + 1];
                dstRow[di + 2] = srcRow[si + 0];
                dstRow[di + 3] = srcRow[si + 3];
            }
        }
    }

    void convertRgbaToRgb(uint8 const* srcPixels, int srcStride, uint8* dstPixels, int width, int height)
    {
        for (int y = 0; y < height; ++y)
        {
            uint8 const* srcRow = srcPixels + static_cast<usize>(y) * static_cast<usize>(srcStride);
            uint8* dstRow = dstPixels + static_cast<usize>(y) * static_cast<usize>(width) * 3u;

            for (int x = 0; x < width; ++x)
            {
                usize const si = static_cast<usize>(x) * 4u;
                usize const di = static_cast<usize>(x) * 3u;
                dstRow[di + 0] = srcRow[si + 0];
                dstRow[di + 1] = srcRow[si + 1];
                dstRow[di + 2] = srcRow[si + 2];
            }
        }
    }

    void convertRgbToRgba(uint8 const* srcPixels, int srcStride, uint8* dstPixels, int width, int height)
    {
        for (int y = 0; y < height; ++y)
        {
            uint8 const* srcRow = srcPixels + static_cast<usize>(y) * static_cast<usize>(srcStride);
            uint8* dstRow = dstPixels + static_cast<usize>(y) * static_cast<usize>(width) * 4u;

            for (int x = 0; x < width; ++x)
            {
                usize const si = static_cast<usize>(x) * 3u;
                usize const di = static_cast<usize>(x) * 4u;
                dstRow[di + 0] = srcRow[si + 0];
                dstRow[di + 1] = srcRow[si + 1];
                dstRow[di + 2] = srcRow[si + 2];
                dstRow[di + 3] = 255;
            }
        }
    }

    void convertGrayToRgb(uint8 const* srcPixels, int srcStride, uint8* dstPixels, int width, int height)
    {
        for (int y = 0; y < height; ++y)
        {
            uint8 const* srcRow = srcPixels + static_cast<usize>(y) * static_cast<usize>(srcStride);
            uint8* dstRow = dstPixels + static_cast<usize>(y) * static_cast<usize>(width) * 3u;

            for (int x = 0; x < width; ++x)
            {
                uint8 const gray = srcRow[static_cast<usize>(x)];
                usize const di = static_cast<usize>(x) * 3u;
                dstRow[di + 0] = gray;
                dstRow[di + 1] = gray;
                dstRow[di + 2] = gray;
            }
        }
    }

    void convertGrayToRgba(uint8 const* srcPixels, int srcStride, uint8* dstPixels, int width, int height)
    {
        for (int y = 0; y < height; ++y)
        {
            uint8 const* srcRow = srcPixels + static_cast<usize>(y) * static_cast<usize>(srcStride);
            uint8* dstRow = dstPixels + static_cast<usize>(y) * static_cast<usize>(width) * 4u;

            for (int x = 0; x < width; ++x)
            {
                uint8 const gray = srcRow[static_cast<usize>(x)];
                usize const di = static_cast<usize>(x) * 4u;
                dstRow[di + 0] = gray;
                dstRow[di + 1] = gray;
                dstRow[di + 2] = gray;
                dstRow[di + 3] = 255;
            }
        }
    }

    void convertGrayAlphaToRgba(uint8 const* srcPixels, int srcStride, uint8* dstPixels, int width, int height)
    {
        for (int y = 0; y < height; ++y)
        {
            uint8 const* srcRow = srcPixels + static_cast<usize>(y) * static_cast<usize>(srcStride);
            uint8* dstRow = dstPixels + static_cast<usize>(y) * static_cast<usize>(width) * 4u;

            for (int x = 0; x < width; ++x)
            {
                usize const si = static_cast<usize>(x) * 2u;
                usize const di = static_cast<usize>(x) * 4u;
                uint8 const gray = srcRow[si + 0];
                uint8 const alpha = srcRow[si + 1];
                dstRow[di + 0] = gray;
                dstRow[di + 1] = gray;
                dstRow[di + 2] = gray;
                dstRow[di + 3] = alpha;
            }
        }
    }

    void convertGrayAlphaToGray(uint8 const* srcPixels, int srcStride, uint8* dstPixels, int width, int height)
    {
        for (int y = 0; y < height; ++y)
        {
            uint8 const* srcRow = srcPixels + static_cast<usize>(y) * static_cast<usize>(srcStride);
            uint8* dstRow = dstPixels + static_cast<usize>(y) * static_cast<usize>(width);

            for (int x = 0; x < width; ++x)
            {
                dstRow[static_cast<usize>(x)] = srcRow[static_cast<usize>(x) * 2u + 0u];
            }
        }
    }

    void convertIndexed8ToRgb(uint8 const* srcPixels, int srcStride, uint8 const* paletteRGBA, uint8* dstPixels, int width, int height)
    {
        for (int y = 0; y < height; ++y)
        {
            uint8 const* srcRow = srcPixels + static_cast<usize>(y) * static_cast<usize>(srcStride);
            uint8* dstRow = dstPixels + static_cast<usize>(y) * static_cast<usize>(width) * 3u;

            for (int x = 0; x < width; ++x)
            {
                uint8 const index = srcRow[static_cast<usize>(x)];
                usize const paletteOffset = static_cast<usize>(index) * 4u;
                usize const di = static_cast<usize>(x) * 3u;

                dstRow[di + 0] = paletteRGBA[paletteOffset + 0];
                dstRow[di + 1] = paletteRGBA[paletteOffset + 1];
                dstRow[di + 2] = paletteRGBA[paletteOffset + 2];
            }
        }
    }

    void convertIndexed8ToRgba(uint8 const* srcPixels, int srcStride, uint8 const* paletteRGBA, uint8* dstPixels, int width, int height)
    {
        for (int y = 0; y < height; ++y)
        {
            uint8 const* srcRow = srcPixels + static_cast<usize>(y) * static_cast<usize>(srcStride);
            uint8* dstRow = dstPixels + static_cast<usize>(y) * static_cast<usize>(width) * 4u;

            for (int x = 0; x < width; ++x)
            {
                uint8 const index = srcRow[static_cast<usize>(x)];
                usize const paletteOffset = static_cast<usize>(index) * 4u;
                usize const di = static_cast<usize>(x) * 4u;

                dstRow[di + 0] = paletteRGBA[paletteOffset + 0];
                dstRow[di + 1] = paletteRGBA[paletteOffset + 1];
                dstRow[di + 2] = paletteRGBA[paletteOffset + 2];
                dstRow[di + 3] = paletteRGBA[paletteOffset + 3];
            }
        }
    }

    Vector<uint8> convertPixelFormat(uint8 const* srcPixels, int srcStride, int width, int height, Data::PixelFormat srcFormat, Data::PixelFormat dstFormat)
    {
        Vector<uint8> result;

        if (srcFormat == dstFormat)
        {
            usize const bytesPerRow = static_cast<usize>(width) * Data::ImageBuffer{.format = srcFormat}.getBytesPerPixel();
            usize const totalBytes = bytesPerRow * static_cast<usize>(height);
            result.resize(totalBytes);
            
            for (int y = 0; y < height; ++y)
            {
                uint8 const* srcRow = srcPixels + static_cast<usize>(y) * static_cast<usize>(srcStride);
                uint8* dstRow = result.asMutablePointer() + static_cast<usize>(y) * bytesPerRow;
                std::memcpy(dstRow, srcRow, bytesPerRow);
            }
            
            return result;
        }

        if (srcFormat == Data::PixelFormat::BGR8 && dstFormat == Data::PixelFormat::RGB8)
        {
            result.resize(static_cast<usize>(width) * static_cast<usize>(height) * 3u);
            convertBgrToRgb(srcPixels, srcStride, result.asMutablePointer(), width, height);
            return result;
        }

        if (srcFormat == Data::PixelFormat::BGR8 && dstFormat == Data::PixelFormat::RGBA8)
        {
            result.resize(static_cast<usize>(width) * static_cast<usize>(height) * 4u);
            convertBgrToRgba(srcPixels, srcStride, result.asMutablePointer(), width, height);
            return result;
        }

        if (srcFormat == Data::PixelFormat::BGRA8 && dstFormat == Data::PixelFormat::RGBA8)
        {
            result.resize(static_cast<usize>(width) * static_cast<usize>(height) * 4u);
            convertBgraToRgba(srcPixels, srcStride, result.asMutablePointer(), width, height);
            return result;
        }

        if (srcFormat == Data::PixelFormat::RGBA8 && dstFormat == Data::PixelFormat::RGB8)
        {
            result.resize(static_cast<usize>(width) * static_cast<usize>(height) * 3u);
            convertRgbaToRgb(srcPixels, srcStride, result.asMutablePointer(), width, height);
            return result;
        }

        if (srcFormat == Data::PixelFormat::RGB8 && dstFormat == Data::PixelFormat::RGBA8)
        {
            result.resize(static_cast<usize>(width) * static_cast<usize>(height) * 4u);
            convertRgbToRgba(srcPixels, srcStride, result.asMutablePointer(), width, height);
            return result;
        }

        if (srcFormat == Data::PixelFormat::Gray8 && dstFormat == Data::PixelFormat::RGB8)
        {
            result.resize(static_cast<usize>(width) * static_cast<usize>(height) * 3u);
            convertGrayToRgb(srcPixels, srcStride, result.asMutablePointer(), width, height);
            return result;
        }

        if (srcFormat == Data::PixelFormat::Gray8 && dstFormat == Data::PixelFormat::RGBA8)
        {
            result.resize(static_cast<usize>(width) * static_cast<usize>(height) * 4u);
            convertGrayToRgba(srcPixels, srcStride, result.asMutablePointer(), width, height);
            return result;
        }

        if (srcFormat == Data::PixelFormat::GrayAlpha8 && dstFormat == Data::PixelFormat::RGBA8)
        {
            result.resize(static_cast<usize>(width) * static_cast<usize>(height) * 4u);
            convertGrayAlphaToRgba(srcPixels, srcStride, result.asMutablePointer(), width, height);
            return result;
        }

        if (srcFormat == Data::PixelFormat::GrayAlpha8 && dstFormat == Data::PixelFormat::Gray8)
        {
            result.resize(static_cast<usize>(width) * static_cast<usize>(height));
            convertGrayAlphaToGray(srcPixels, srcStride, result.asMutablePointer(), width, height);
            return result;
        }

        return result;
    }

    Vector<uint8> convertPixelFormat(uint8 const* srcPixels, int srcStride, uint8 const* paletteRGBA, int width, int height, Data::PixelFormat srcFormat, Data::PixelFormat dstFormat)
    {
        Vector<uint8> result;

        if (srcFormat == dstFormat)
        {
            usize const bytesPerRow = static_cast<usize>(width) * Data::ImageBuffer{.format = srcFormat}.getBytesPerPixel();
            usize const totalBytes = bytesPerRow * static_cast<usize>(height);
            result.resize(totalBytes);
            
            for (int y = 0; y < height; ++y)
            {
                uint8 const* srcRow = srcPixels + static_cast<usize>(y) * static_cast<usize>(srcStride);
                uint8* dstRow = result.asMutablePointer() + static_cast<usize>(y) * bytesPerRow;
                std::memcpy(dstRow, srcRow, bytesPerRow);
            }
            
            return result;
        }

        if (srcFormat == Data::PixelFormat::Indexed8)
        {
            if (paletteRGBA == nullptr)
            {
                return result;
            }

            if (dstFormat == Data::PixelFormat::RGB8)
            {
                result.resize(static_cast<usize>(width) * static_cast<usize>(height) * 3u);
                convertIndexed8ToRgb(srcPixels, srcStride, paletteRGBA, result.asMutablePointer(), width, height);
                return result;
            }

            if (dstFormat == Data::PixelFormat::RGBA8)
            {
                result.resize(static_cast<usize>(width) * static_cast<usize>(height) * 4u);
                convertIndexed8ToRgba(srcPixels, srcStride, paletteRGBA, result.asMutablePointer(), width, height);
                return result;
            }
        }

        return convertPixelFormat(srcPixels, srcStride, width, height, srcFormat, dstFormat);
    }
}
