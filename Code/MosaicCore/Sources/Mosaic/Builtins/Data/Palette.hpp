#pragma once

#include "Mosaic/Core/Assert.hpp"
#include "Mosaic/Core/Color.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Core/TypeInfo/TypeInfo.hpp"
#include "Mosaic/Core/Foundation.hpp"

namespace Mosaic::Data
{
    enum class PaletteFormat
    {
        Unknown,
        RGB8,
        RGBA8,
    };

    enum class ColorSpace
    {
        Unknown,
        sRGB,
        AdobeRGB,
        ProPhotoRGB,
        Rec709,
        Rec2020,
        DisplayP3,
        ACEScg,
    };

    struct Palette final
    {
        Vector<uint8> data;
        PaletteFormat format = PaletteFormat::RGBA8;
        usize colorCount = 0;
        Optional<ColorSpace> colorSpace;

        usize getStride() const
        {
            switch (format)
            {
                case PaletteFormat::RGB8:
                    return 3;

                case PaletteFormat::RGBA8:
                    return 4;

                case PaletteFormat::Unknown:
                    return 0;

                default:
                    MOSAIC_UNREACHABLE("Data");
                    return 0;
            }
        }

        bool isValid() const
        {
            if (format == PaletteFormat::Unknown || colorCount == 0)
            {
                return false;
            }

            usize const stride = getStride();
            if (stride == 0)
            {
                return false;
            }

            return data.getCount() >= colorCount * stride;
        }

        Optional<Color> getColor(usize index) const
        {
            if (index >= colorCount || !isValid())
            {
                return {};
            }

            usize const stride = getStride();
            usize const offset = index * stride;

            if (format == PaletteFormat::RGB8)
            {
                return Color(data[offset + 0], data[offset + 1], data[offset + 2], 255);
            }

            if (format == PaletteFormat::RGBA8)
            {
                return Color(data[offset + 0], data[offset + 1], data[offset + 2], data[offset + 3]);
            }

            return {};
        }

        Vector<Color> toColors() const
        {
            Vector<Color> colors;
            colors.reserve(colorCount);

            for (usize i = 0; i < colorCount; ++i)
            {
                auto color = getColor(i);
                if (color.hasValue())
                {
                    colors.append(color.getValue());
                }
            }

            return colors;
        }

        static Palette fromColors(Vector<Color> const& colors, PaletteFormat format = PaletteFormat::RGBA8)
        {
            Palette palette;
            palette.format = format;
            palette.colorCount = colors.getCount();

            usize const stride = palette.getStride();
            palette.data.resize(palette.colorCount * stride);

            for (usize i = 0; i < colors.getCount(); ++i)
            {
                usize const offset = i * stride;
                Color const& color = colors[i];

                if (format == PaletteFormat::RGB8)
                {
                    palette.data[offset + 0] = color.red;
                    palette.data[offset + 1] = color.green;
                    palette.data[offset + 2] = color.blue;
                }
                else if (format == PaletteFormat::RGBA8)
                {
                    palette.data[offset + 0] = color.red;
                    palette.data[offset + 1] = color.green;
                    palette.data[offset + 2] = color.blue;
                    palette.data[offset + 3] = color.alpha;
                }
            }

            return palette;
        }

        /// @brief Create a palette from raw RGB data
        /// @param data Pointer to RGB color data (3 bytes per color)
        /// @param colorCount Number of colors in the palette
        /// @return Palette in RGBA8 format
        static Palette fromRgb8(uint8 const* data, usize colorCount)
        {
            Palette palette;
            palette.format = PaletteFormat::RGBA8;
            palette.colorCount = colorCount;
            palette.data.resize(colorCount * 4);
            palette.colorSpace = ColorSpace::sRGB;

            for (usize i = 0; i < colorCount; ++i)
            {
                palette.data[i * 4 + 0] = data[i * 3 + 0];
                palette.data[i * 4 + 1] = data[i * 3 + 1];
                palette.data[i * 4 + 2] = data[i * 3 + 2];
                palette.data[i * 4 + 3] = 255;
            }

            return palette;
        }

        /// @brief Create a palette from raw RGBA data
        /// @param data Pointer to RGBA color data (4 bytes per color)
        /// @param colorCount Number of colors in the palette
        /// @return Palette in RGBA8 format
        static Palette fromRgba8(uint8 const* data, usize colorCount)
        {
            Palette palette;
            palette.format = PaletteFormat::RGBA8;
            palette.colorCount = colorCount;
            palette.data.resize(colorCount * 4);
            palette.colorSpace = ColorSpace::sRGB;

            for (usize i = 0; i < colorCount; ++i)
            {
                palette.data[i * 4 + 0] = data[i * 4 + 0];
                palette.data[i * 4 + 1] = data[i * 4 + 1];
                palette.data[i * 4 + 2] = data[i * 4 + 2];
                palette.data[i * 4 + 3] = data[i * 4 + 3];
            }

            return palette;
        }

        /// @brief Create a palette from raw 6-bit VGA RGB data (values 0-63)
        /// @param data Pointer to 6-bit RGB color data (3 bytes per color)
        /// @param colorCount Number of colors in the palette
        /// @return Palette in RGBA8 format with values scaled to 0-255
        static Palette fromVgaRgb6(uint8 const* data, usize colorCount)
        {
            Palette palette;
            palette.format = PaletteFormat::RGBA8;
            palette.colorCount = colorCount;
            palette.data.resize(colorCount * 4);
            palette.colorSpace = ColorSpace::sRGB;

            for (usize i = 0; i < colorCount; ++i)
            {
                palette.data[i * 4 + 0] = static_cast<uint8>((data[i * 3 + 0] * 255) / 63);
                palette.data[i * 4 + 1] = static_cast<uint8>((data[i * 3 + 1] * 255) / 63);
                palette.data[i * 4 + 2] = static_cast<uint8>((data[i * 3 + 2] * 255) / 63);
                palette.data[i * 4 + 3] = 255;
            }

            return palette;
        }

        uint8 const* asPointer() const
        {
            return data.asPointer();
        }

        uint8* asMutablePointer()
        {
            return data.asMutablePointer();
        }

        bool isEmpty() const
        {
            return data.isEmpty();
        }

        usize getCount() const
        {
            return data.getCount();
        }

        uint8 const& operator[](usize index) const
        {
            return data[index];
        }

        uint8& operator[](usize index)
        {
            return data[index];
        }

        void resize(usize size, uint8 value = 0)
        {
            data.resize(size, value);
        }

        void removeAll()
        {
            data.removeAll();
        }

        void shrinkToFit()
        {
            data.shrinkToFit();
        }

        MOSAIC_TYPE_INFO(Palette)
        MOSAIC_FIELD(data)
        MOSAIC_FIELD(format)
        MOSAIC_FIELD(colorCount)
        MOSAIC_FIELD(colorSpace)
        MOSAIC_PROPERTY_READONLY(getStride)
    };

    MOSAIC_ENUM_TYPE(PaletteFormat)
    MOSAIC_ENUM_VALUE(PaletteFormat, Unknown)
    MOSAIC_ENUM_VALUE(PaletteFormat, RGB8)
    MOSAIC_ENUM_VALUE(PaletteFormat, RGBA8)

    MOSAIC_ENUM_TYPE(ColorSpace)
    MOSAIC_ENUM_VALUE(ColorSpace, Unknown)
    MOSAIC_ENUM_VALUE(ColorSpace, sRGB)
    MOSAIC_ENUM_VALUE(ColorSpace, AdobeRGB)
    MOSAIC_ENUM_VALUE(ColorSpace, ProPhotoRGB)
    MOSAIC_ENUM_VALUE(ColorSpace, Rec709)
    MOSAIC_ENUM_VALUE(ColorSpace, Rec2020)
    MOSAIC_ENUM_VALUE(ColorSpace, DisplayP3)
    MOSAIC_ENUM_VALUE(ColorSpace, ACEScg)
}
