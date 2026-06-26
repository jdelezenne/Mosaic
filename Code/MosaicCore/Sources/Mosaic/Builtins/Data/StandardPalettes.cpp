#include "Mosaic/Builtins/Data/StandardPalettes.hpp"

namespace Mosaic::Data::StandardPalettes
{
    Palette const& cga4()
    {
        static Palette const palette = []()
        {
            static constexpr uint8 cgaColors[] = {
                0x00, 0x00, 0x00, 0xFF,
                0x00, 0xFF, 0xFF, 0xFF,
                0xFF, 0x00, 0xFF, 0xFF,
                0xFF, 0xFF, 0xFF, 0xFF,
            };

            Palette pal;
            pal.format = PaletteFormat::RGBA8;
            pal.colorCount = 4;
            pal.data.resize(static_cast<usize>(4 * 4));
            pal.colorSpace = ColorSpace::sRGB;

            for (usize i = 0; i < 4; ++i)
            {
                pal.data[i * 4 + 0] = cgaColors[i * 4 + 0];
                pal.data[i * 4 + 1] = cgaColors[i * 4 + 1];
                pal.data[i * 4 + 2] = cgaColors[i * 4 + 2];
                pal.data[i * 4 + 3] = cgaColors[i * 4 + 3];
            }

            return pal;
        }();

        return palette;
    }

    Palette const& ega16()
    {
        static Palette const palette = []()
        {
            static constexpr uint8 egaColors[] = {
                0x00, 0x00, 0x00, 0xFF,  0x00, 0x00, 0xAA, 0xFF,
                0x00, 0xAA, 0x00, 0xFF,  0x00, 0xAA, 0xAA, 0xFF,
                0xAA, 0x00, 0x00, 0xFF,  0xAA, 0x00, 0xAA, 0xFF,
                0xAA, 0x55, 0x00, 0xFF,  0xAA, 0xAA, 0xAA, 0xFF,
                0x55, 0x55, 0x55, 0xFF,  0x55, 0x55, 0xFF, 0xFF,
                0x55, 0xFF, 0x55, 0xFF,  0x55, 0xFF, 0xFF, 0xFF,
                0xFF, 0x55, 0x55, 0xFF,  0xFF, 0x55, 0xFF, 0xFF,
                0xFF, 0xFF, 0x55, 0xFF,  0xFF, 0xFF, 0xFF, 0xFF,
            };

            Palette pal;
            pal.format = PaletteFormat::RGBA8;
            pal.colorCount = 16;
            pal.data.resize(static_cast<usize>(16 * 4));
            pal.colorSpace = ColorSpace::sRGB;

            for (usize i = 0; i < 16; ++i)
            {
                pal.data[i * 4 + 0] = egaColors[i * 4 + 0];
                pal.data[i * 4 + 1] = egaColors[i * 4 + 1];
                pal.data[i * 4 + 2] = egaColors[i * 4 + 2];
                pal.data[i * 4 + 3] = egaColors[i * 4 + 3];
            }

            return pal;
        }();

        return palette;
    }

    Palette const& vga256()
    {
        static Palette const palette = []()
        {
            Palette pal;
            pal.format = PaletteFormat::RGBA8;
            pal.colorCount = 256;
            pal.data.resize(static_cast<usize>(256 * 4));
            pal.colorSpace = ColorSpace::sRGB;

            usize index = 0;

            for (int r = 0; r < 6; ++r)
            {
                for (int g = 0; g < 6; ++g)
                {
                    for (int b = 0; b < 6; ++b)
                    {
                        if (index < 216)
                        {
                            pal.data[index * 4 + 0] = static_cast<uint8>(r * 51);
                            pal.data[index * 4 + 1] = static_cast<uint8>(g * 51);
                            pal.data[index * 4 + 2] = static_cast<uint8>(b * 51);
                            pal.data[index * 4 + 3] = 255;
                            ++index;
                        }
                    }
                }
            }

            for (int i = 0; i < 40 && index < 256; ++i)
            {
                uint8 const gray = static_cast<uint8>(8 + i * 6);
                pal.data[index * 4 + 0] = gray;
                pal.data[index * 4 + 1] = gray;
                pal.data[index * 4 + 2] = gray;
                pal.data[index * 4 + 3] = 255;
                ++index;
            }

            return pal;
        }();

        return palette;
    }
}

