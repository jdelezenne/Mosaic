#pragma once

#include "Mosaic/Builtins/Data/Palette.hpp"
#include "Mosaic/Core/Assert.hpp"
#include "Mosaic/Core/Optional.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/TypeInfo/TypeInfo.hpp"
#include "Mosaic/Core/Vector.hpp"

namespace Mosaic::Data
{
    enum class PixelFormat
    {
        Unknown,
        Indexed8,
        RGB8,
        RGBA8,
        BGR8,
        BGRA8,
        Gray8,
        GrayAlpha8,
        Gray16,
        GrayAlpha16,
        RGB16,
        RGBA16,
        BGR16,
        BGRA16,
        RGB32F,
        RGBA32F,
    };

    struct ImageBuffer final
    {
        int width = 0;
        int height = 0;
        int channels = 0;
        int bitDepth = 8;
        PixelFormat format = PixelFormat::Unknown;
        ColorSpace colorSpace = ColorSpace::Unknown;

        int stride = 0;
        Optional<Palette> palette;
        Vector<uint8> pixels;

        usize getBytesPerPixel() const
        {
            switch (format)
            {
                case PixelFormat::Indexed8:
                case PixelFormat::Gray8:
                    return 1;
                    
                case PixelFormat::Gray16:
                case PixelFormat::GrayAlpha8:
                    return 2;
                    
                case PixelFormat::GrayAlpha16:
                    return 4;
                    
                case PixelFormat::RGB8:
                case PixelFormat::BGR8:
                    return 3;
                    
                case PixelFormat::RGBA8:
                case PixelFormat::BGRA8:
                    return 4;
                    
                case PixelFormat::RGB16:
                case PixelFormat::BGR16:
                    return 6;
                    
                case PixelFormat::RGBA16:
                case PixelFormat::BGRA16:
                    return 8;
                    
                case PixelFormat::RGB32F:
                    return 12;
                    
                case PixelFormat::RGBA32F:
                    return 16;
                    
                case PixelFormat::Unknown:
                    return 0;
                    
                default:
                    MOSAIC_UNREACHABLE("Data");
                    return 0;
            }
        }

        bool hasAlpha() const
        {
            switch (format)
            {
                case PixelFormat::RGBA8:
                case PixelFormat::BGRA8:
                case PixelFormat::GrayAlpha8:
                case PixelFormat::GrayAlpha16:
                case PixelFormat::RGBA16:
                case PixelFormat::BGRA16:
                case PixelFormat::RGBA32F:
                    return true;
                    
                case PixelFormat::Unknown:
                case PixelFormat::Indexed8:
                case PixelFormat::RGB8:
                case PixelFormat::BGR8:
                case PixelFormat::Gray8:
                case PixelFormat::Gray16:
                case PixelFormat::RGB16:
                case PixelFormat::BGR16:
                case PixelFormat::RGB32F:
                    return false;
                    
                default:
                    MOSAIC_UNREACHABLE("Data");
                    return false;
            }
        }

        bool isValid() const
        {
            return format != PixelFormat::Unknown &&
                   width > 0 &&
                   height > 0;
        }

        MOSAIC_TYPE_INFO(ImageBuffer)
        MOSAIC_FIELD(width)
        MOSAIC_FIELD(height)
        MOSAIC_FIELD(channels)
        MOSAIC_FIELD(bitDepth)
        MOSAIC_FIELD(format)
        MOSAIC_FIELD(colorSpace)
        MOSAIC_FIELD(stride)
        MOSAIC_FIELD(palette)
        MOSAIC_FIELD(pixels)
        MOSAIC_PROPERTY_READONLY(getBytesPerPixel)
        MOSAIC_PROPERTY_READONLY(hasAlpha)
    };

    struct Hotspot final
    {
        int x = 0;
        int y = 0;

        MOSAIC_TYPE_INFO(Hotspot)
        MOSAIC_FIELD(x)
        MOSAIC_FIELD(y)
    };

    struct ImageFrame final
    {
        ImageBuffer image;
        Optional<Hotspot> hotspot;
        Optional<int> durationMs;

        MOSAIC_TYPE_INFO(ImageFrame)
        MOSAIC_FIELD(image)
        MOSAIC_FIELD(hotspot)
        MOSAIC_FIELD(durationMs)
    };

    struct Image final
    {
        Vector<ImageFrame> frames;
        Optional<int> loopCount;

        bool isValid() const
        {
            if (frames.isEmpty())
            {
                return false;
            }
            return frames[0].image.isValid();
        }

        bool isAnimated() const
        {
            for (auto const& f : frames)
            {
                if (f.durationMs.hasValue())
                {
                    return true;
                }
            }
            return false;
        }

        MOSAIC_TYPE_INFO(Image)
        MOSAIC_FIELD(frames)
        MOSAIC_FIELD(loopCount)
    };
}
