#include "BmpDib.hpp"

#include "Ark/Collections/ByteOrder.hpp"
#include <cstring>

namespace Mosaic::Bmp
{
    namespace
    {
        struct RleDecodeResult
        {
            bool success = false;
            Vector<uint8> pixels;
        };

        RleDecodeResult decodeRle8(uint8 const* data, usize size, usize offset, int32 width, uint32 height)
        {
            RleDecodeResult result;
            usize const pixelCount = static_cast<usize>(width) * height;
            result.pixels.resize(pixelCount, 0);

            usize pos = offset;
            usize x = 0;
            usize y = 0;
            usize pixelIndex = 0;

            while (pos < size && y < height)
            {
                if (pos + 1 >= size)
                {
                    break;
                }

                uint8 const count = data[pos++];
                uint8 const value = data[pos++];

                if (count > 0)
                {
                    for (usize i = 0; i < count && pixelIndex < pixelCount; ++i)
                    {
                        result.pixels[pixelIndex++] = value;
                    }
                    x += count;
                }
                else
                {
                    switch (value)
                    {
                        case 0x00:
                            x = 0;
                            y++;
                            pixelIndex = y * static_cast<usize>(width);
                            break;

                        case 0x01:
                            result.success = true;
                            return result;

                        case 0x02:
                            if (pos + 1 >= size)
                            {
                                return result;
                            }
                            x += data[pos++];
                            y += data[pos++];
                            pixelIndex = y * static_cast<usize>(width) + x;
                            break;

                        default:
                        {
                            usize const literalCount = value;
                            for (usize i = 0; i < literalCount && pos < size && pixelIndex < pixelCount; ++i)
                            {
                                result.pixels[pixelIndex++] = data[pos++];
                            }
                            x += literalCount;
                            if ((literalCount & 1) != 0)
                            {
                                pos++;
                            }
                            break;
                        }
                    }
                }
            }

            result.success = (y >= height || pixelIndex == pixelCount);
            return result;
        }

        RleDecodeResult decodeRle4(uint8 const* data, usize size, usize offset, int32 width, uint32 height)
        {
            RleDecodeResult result;
            usize const pixelCount = static_cast<usize>(width) * height;
            result.pixels.resize(pixelCount, 0);

            usize pos = offset;
            usize x = 0;
            usize y = 0;
            usize pixelIndex = 0;

            while (pos < size && y < height)
            {
                if (pos + 1 >= size)
                {
                    break;
                }

                uint8 const count = data[pos++];
                uint8 const value = data[pos++];

                if (count > 0)
                {
                    for (usize i = 0; i < count && pixelIndex < pixelCount; ++i)
                    {
                        uint8 const nibble = ((i & 1) != 0) ? (value & 0x0F) : ((value >> 4) & 0x0F);
                        result.pixels[pixelIndex++] = nibble;
                    }
                    x += count;
                }
                else
                {
                    switch (value)
                    {
                        case 0x00:
                            x = 0;
                            y++;
                            pixelIndex = y * static_cast<usize>(width);
                            break;

                        case 0x01:
                            result.success = true;
                            return result;

                        case 0x02:
                            if (pos + 1 >= size)
                            {
                                return result;
                            }
                            x += data[pos++];
                            y += data[pos++];
                            pixelIndex = y * static_cast<usize>(width) + x;
                            break;

                        default:
                        {
                            usize const literalCount = value;
                            for (usize i = 0; i < literalCount && pixelIndex < pixelCount; ++i)
                            {
                                if ((i & 1) == 0)
                                {
                                    if (pos >= size)
                                    {
                                        return result;
                                    }
                                    uint8 const byte = data[pos++];
                                    result.pixels[pixelIndex++] = (byte >> 4) & 0x0F;
                                    if (i + 1 < literalCount && pixelIndex < pixelCount)
                                    {
                                        result.pixels[pixelIndex++] = byte & 0x0F;
                                        ++i;
                                    }
                                }
                            }
                            x += literalCount;
                            usize const byteCount = (literalCount + 1) / 2;
                            if ((byteCount & 1) != 0)
                            {
                                pos++;
                            }
                            break;
                        }
                    }
                }
            }

            result.success = (y >= height || pixelIndex == pixelCount);
            return result;
        }

        uint8 countBits(uint32 mask)
        {
            uint8 count = 0;
            while (mask != 0u)
            {
                count += (mask & 1);
                mask >>= 1;
            }
            return count;
        }

        uint8 findFirstBit(uint32 mask)
        {
            if (mask == 0u)
            {
                return 0;
            }
            uint8 pos = 0;
            while ((mask & 1) == 0)
            {
                mask >>= 1;
                ++pos;
            }
            return pos;
        }

        uint8 extractChannel(uint16 pixel, uint32 mask)
        {
            if (mask == 0u)
            {
                return 0;
            }
            uint8 const shift = findFirstBit(mask);
            uint8 const bits = countBits(mask);
            uint16 const value = (pixel & mask) >> shift;
            if (bits >= 8)
            {
                return static_cast<uint8>(value >> (bits - 8));
            }
            return static_cast<uint8>((value << (8 - bits)) | (value >> (bits - (8 - bits))));
        }

        uint8 extractChannel32(uint32 pixel, uint32 mask)
        {
            if (mask == 0u)
            {
                return 0;
            }
            uint8 const shift = findFirstBit(mask);
            uint8 const bits = countBits(mask);
            uint32 const value = (pixel & mask) >> shift;
            if (bits >= 8)
            {
                return static_cast<uint8>(value >> (bits - 8));
            }
            return static_cast<uint8>((value << (8 - bits)) | (value >> (bits - (8 - bits))));
        }
    }

    BmpDibResult decodeBmpDib(uint8 const* data, usize size, Optional<uint32> const& rowsOverride)
    {
        BmpDibResult result;
        if (data == nullptr || size < 12)
        {
            return result;
        }

        Ark::Collections::Slice<uint8 const> const bytes(data, size);

        uint32 const headerSize = Ark::ByteSwap::loadUInt32LE(bytes.subslice(0));
        if (headerSize < 12 || headerSize > size)
        {
            return result;
        }

        constexpr uint32 coreHeaderSize = 12u;
        constexpr uint32 coreHeader2Size = 16u;
        constexpr uint32 infoHeaderSize = 40u;
        constexpr uint32 infoHeaderV2Size = 52u;
        constexpr uint32 infoHeaderV3Size = 56u;
        constexpr uint32 os2HeaderSize = 64u;
        constexpr uint32 infoHeaderV4Size = 108u;
        constexpr uint32 infoHeaderV5Size = 124u;
        constexpr uint32 compressionRgb = 0u;
        constexpr uint32 compressionRle8 = 1u;
        constexpr uint32 compressionRle4 = 2u;
        constexpr uint32 compressionBitfields = 3u;
        constexpr uint32 compressionJpeg = 4u;
        constexpr uint32 compressionPng = 5u;
        constexpr uint32 compressionAlphaBitfields = 6u;

        int32 width = 0;
        int32 height = 0;
        uint16 planes = 0;
        uint16 bpp = 0;
        uint32 compression = 0;
        uint32 colorsUsed = 0;
        [[maybe_unused]] uint32 imageSize = 0;
        uint32 redMask = 0;
        uint32 greenMask = 0;
        uint32 blueMask = 0;
        uint32 alphaMask = 0;

        if (headerSize == coreHeaderSize)
        {
            width = static_cast<int32>(Ark::ByteSwap::loadUInt16LE(bytes.subslice(4)));
            height = static_cast<int32>(Ark::ByteSwap::loadUInt16LE(bytes.subslice(6)));
            planes = Ark::ByteSwap::loadUInt16LE(bytes.subslice(8));
            bpp = Ark::ByteSwap::loadUInt16LE(bytes.subslice(10));
            compression = compressionRgb;
        }
        else if (headerSize == coreHeader2Size)
        {
            width = static_cast<int32>(Ark::ByteSwap::loadUInt32LE(bytes.subslice(4)));
            height = static_cast<int32>(Ark::ByteSwap::loadUInt32LE(bytes.subslice(8)));
            planes = Ark::ByteSwap::loadUInt16LE(bytes.subslice(12));
            bpp = Ark::ByteSwap::loadUInt16LE(bytes.subslice(14));
            compression = compressionRgb;
        }
        else if (
            headerSize == infoHeaderSize ||
            headerSize == infoHeaderV2Size ||
            headerSize == infoHeaderV3Size ||
            headerSize == os2HeaderSize ||
            headerSize == infoHeaderV4Size ||
            headerSize == infoHeaderV5Size)
        {
            width = static_cast<int32>(Ark::ByteSwap::loadUInt32LE(bytes.subslice(4)));
            height = static_cast<int32>(Ark::ByteSwap::loadUInt32LE(bytes.subslice(8)));
            planes = Ark::ByteSwap::loadUInt16LE(bytes.subslice(12));
            bpp = Ark::ByteSwap::loadUInt16LE(bytes.subslice(14));
            compression = Ark::ByteSwap::loadUInt32LE(bytes.subslice(16));
            imageSize = Ark::ByteSwap::loadUInt32LE(bytes.subslice(20));
            colorsUsed = Ark::ByteSwap::loadUInt32LE(bytes.subslice(32));

            if (headerSize == os2HeaderSize)
            {
                if (compression == compressionJpeg || compression == compressionPng)
                {
                    return result;
                }
            }
            else if (headerSize >= infoHeaderV2Size)
            {
                redMask = Ark::ByteSwap::loadUInt32LE(bytes.subslice(40));
                greenMask = Ark::ByteSwap::loadUInt32LE(bytes.subslice(44));
                blueMask = Ark::ByteSwap::loadUInt32LE(bytes.subslice(48));
                if (headerSize >= infoHeaderV3Size && headerSize != os2HeaderSize)
                {
                    alphaMask = Ark::ByteSwap::loadUInt32LE(bytes.subslice(52));
                }
            }
        }
        else
        {
            return result;
        }

        if (planes != 1 || width <= 0 || height == 0)
        {
            return result;
        }

        bool const bottomUp = height > 0;
        uint32 absHeight = static_cast<uint32>(bottomUp ? height : -height);
        if (rowsOverride.hasValue())
        {
            absHeight = *rowsOverride;
        }

        usize paletteOffset = headerSize;
        if (headerSize == infoHeaderSize && (compression == compressionBitfields || compression == compressionAlphaBitfields))
        {
            usize masksSize = 12u;
            if (paletteOffset + 16u <= size)
            {
                masksSize = 16u;
                redMask = Ark::ByteSwap::loadUInt32LE(bytes.subslice(headerSize + 0));
                greenMask = Ark::ByteSwap::loadUInt32LE(bytes.subslice(headerSize + 4));
                blueMask = Ark::ByteSwap::loadUInt32LE(bytes.subslice(headerSize + 8));
                if (compression == compressionAlphaBitfields)
                {
                    alphaMask = Ark::ByteSwap::loadUInt32LE(bytes.subslice(headerSize + 12));
                }
            }
            else
            {
                redMask = Ark::ByteSwap::loadUInt32LE(bytes.subslice(headerSize + 0));
                greenMask = Ark::ByteSwap::loadUInt32LE(bytes.subslice(headerSize + 4));
                blueMask = Ark::ByteSwap::loadUInt32LE(bytes.subslice(headerSize + 8));
            }

            paletteOffset += masksSize;
        }

        usize paletteCount = 0;
        if (bpp <= 8)
        {
            if (colorsUsed == 0)
            {
                colorsUsed = 1u << bpp;
            }

            paletteCount = colorsUsed;
            if (paletteOffset + paletteCount * 4 > size)
            {
                return result;
            }
        }

        usize const pixelArrayOffset = paletteOffset + paletteCount * 4;
        if (pixelArrayOffset >= size)
        {
            return result;
        }

        result.pixelArrayOffset = pixelArrayOffset;
        result.bottomUp = bottomUp;

        result.image.width = width;
        result.image.height = static_cast<int>(absHeight);

        if (bpp == 24 && compression == compressionRgb)
        {
            result.image.format = Data::PixelFormat::BGR8;
            result.image.bitDepth = 8;
            result.image.channels = 3;
            result.image.stride = width * 3;
            usize const rowStride = ((static_cast<usize>(width) * 3u + 3u) & ~3u);
            result.rowStride = rowStride;
            result.pixels.resize(static_cast<usize>(width) * static_cast<usize>(absHeight) * 3u);

            for (uint32 row = 0; row < absHeight; ++row)
            {
                uint32 const srcRow = bottomUp ? (absHeight - 1u - row) : row;
                usize const so = static_cast<usize>(srcRow) * rowStride;
                usize const dof = static_cast<usize>(row) * static_cast<usize>(width) * 3u;
                if (so + static_cast<usize>(width) * 3u > size - pixelArrayOffset)
                {
                    return result;
                }
                std::memcpy(&result.pixels[dof], data + pixelArrayOffset + so, static_cast<usize>(width) * 3u);
            }
            result.success = true;
            return result;
        }
        else if (bpp == 32 && (compression == compressionRgb || compression == compressionBitfields || compression == compressionAlphaBitfields))
        {
            result.image.format = Data::PixelFormat::BGRA8;
            result.image.bitDepth = 8;
            result.image.channels = 4;
            result.image.stride = width * 4;
            usize const rowStride = static_cast<usize>(width) * 4u;
            result.rowStride = rowStride;
            result.pixels.resize(static_cast<usize>(width) * static_cast<usize>(absHeight) * 4u);

            if (compression == compressionRgb || (redMask == 0 && greenMask == 0 && blueMask == 0))
            {
                for (uint32 row = 0; row < absHeight; ++row)
                {
                    uint32 const srcRow = bottomUp ? (absHeight - 1u - row) : row;
                    usize const so = static_cast<usize>(srcRow) * rowStride;
                    usize const dof = static_cast<usize>(row) * static_cast<usize>(width) * 4u;
                    if (so + static_cast<usize>(width) * 4u > size - pixelArrayOffset)
                    {
                        return result;
                    }
                    std::memcpy(&result.pixels[dof], data + pixelArrayOffset + so, static_cast<usize>(width) * 4u);
                }
            }
            else
            {
                for (uint32 row = 0; row < absHeight; ++row)
                {
                    uint32 const srcRow = bottomUp ? (absHeight - 1u - row) : row;
                    usize const srcOffset = pixelArrayOffset + static_cast<usize>(srcRow) * rowStride;
                    usize const dstOffset = static_cast<usize>(row) * static_cast<usize>(width) * 4u;

                    for (int32 x = 0; x < width; ++x)
                    {
                        if (srcOffset + static_cast<usize>(x) * 4u + 3u >= size)
                        {
                            return result;
                        }
                        uint32 const pixel = Ark::ByteSwap::loadUInt32LE(bytes.subslice(srcOffset + static_cast<usize>(x) * 4u));
                        uint8 const b = extractChannel32(pixel, blueMask);
                        uint8 const g = extractChannel32(pixel, greenMask);
                        uint8 const r = extractChannel32(pixel, redMask);
                        uint8 const a = (alphaMask != 0u) ? extractChannel32(pixel, alphaMask) : 255;

                        result.pixels[dstOffset + static_cast<usize>(x) * 4u + 0] = b;
                        result.pixels[dstOffset + static_cast<usize>(x) * 4u + 1] = g;
                        result.pixels[dstOffset + static_cast<usize>(x) * 4u + 2] = r;
                        result.pixels[dstOffset + static_cast<usize>(x) * 4u + 3] = a;
                    }
                }
            }
            result.success = true;
            return result;
        }
        else if (bpp == 16 && (compression == compressionRgb || compression == compressionBitfields || compression == compressionAlphaBitfields))
        {
            if (redMask == 0u && greenMask == 0u && blueMask == 0u)
            {
                redMask = 0x7C00;
                greenMask = 0x03E0;
                blueMask = 0x001F;
            }

            result.image.format = (alphaMask != 0u) ? Data::PixelFormat::BGRA8 : Data::PixelFormat::BGR8;
            result.image.bitDepth = 8;
            result.image.channels = (alphaMask != 0u) ? 4 : 3;
            usize const dstBytesPerPixel = (alphaMask != 0u) ? 4u : 3u;
            result.image.stride = width * static_cast<int32>(dstBytesPerPixel);
            usize const rowStride = ((static_cast<usize>(width) * 2u + 3u) & ~3u);
            result.rowStride = rowStride;
            result.pixels.resize(static_cast<usize>(width) * static_cast<usize>(absHeight) * dstBytesPerPixel);

            for (uint32 row = 0; row < absHeight; ++row)
            {
                uint32 const srcRow = bottomUp ? (absHeight - 1u - row) : row;
                usize const srcOffset = pixelArrayOffset + static_cast<usize>(srcRow) * rowStride;
                usize const dstOffset = static_cast<usize>(row) * static_cast<usize>(width) * dstBytesPerPixel;

                for (int32 x = 0; x < width; ++x)
                {
                    if (srcOffset + static_cast<usize>(x) * 2u + 1u >= size)
                    {
                        return result;
                    }
                    uint16 const pixel = Ark::ByteSwap::loadUInt16LE(bytes.subslice(srcOffset + static_cast<usize>(x) * 2u));
                    uint8 const b = extractChannel(pixel, static_cast<uint16>(blueMask));
                    uint8 const g = extractChannel(pixel, static_cast<uint16>(greenMask));
                    uint8 const r = extractChannel(pixel, static_cast<uint16>(redMask));
                    uint8 const a = (alphaMask != 0u) ? extractChannel(pixel, static_cast<uint16>(alphaMask)) : 255;

                    result.pixels[dstOffset + static_cast<usize>(x) * dstBytesPerPixel + 0] = b;
                    result.pixels[dstOffset + static_cast<usize>(x) * dstBytesPerPixel + 1] = g;
                    result.pixels[dstOffset + static_cast<usize>(x) * dstBytesPerPixel + 2] = r;
                    if (alphaMask != 0u)
                    {
                        result.pixels[dstOffset + static_cast<usize>(x) * dstBytesPerPixel + 3] = a;
                    }
                }
            }
            result.success = true;
            return result;
        }
        else if (bpp == 48 && compression == compressionRgb)
        {
            result.image.format = Data::PixelFormat::BGR16;
            result.image.bitDepth = 16;
            result.image.channels = 3;
            result.image.stride = width * 6;
            usize const rowStride = static_cast<usize>(width) * 6u;
            result.rowStride = rowStride;
            result.pixels.resize(static_cast<usize>(width) * static_cast<usize>(absHeight) * 6u);

            for (uint32 row = 0; row < absHeight; ++row)
            {
                uint32 const srcRow = bottomUp ? (absHeight - 1u - row) : row;
                usize const so = static_cast<usize>(srcRow) * rowStride;
                usize const dof = static_cast<usize>(row) * static_cast<usize>(width) * 6u;
                if (so + static_cast<usize>(width) * 6u > size - pixelArrayOffset)
                {
                    return result;
                }
                std::memcpy(&result.pixels[dof], data + pixelArrayOffset + so, static_cast<usize>(width) * 6u);
            }
            result.success = true;
            return result;
        }
        else if (bpp == 64 && compression == compressionRgb)
        {
            result.image.format = Data::PixelFormat::BGRA16;
            result.image.bitDepth = 16;
            result.image.channels = 4;
            result.image.stride = width * 8;
            usize const rowStride = static_cast<usize>(width) * 8u;
            result.rowStride = rowStride;
            result.pixels.resize(static_cast<usize>(width) * static_cast<usize>(absHeight) * 8u);

            for (uint32 row = 0; row < absHeight; ++row)
            {
                uint32 const srcRow = bottomUp ? (absHeight - 1u - row) : row;
                usize const so = static_cast<usize>(srcRow) * rowStride;
                usize const dof = static_cast<usize>(row) * static_cast<usize>(width) * 8u;
                if (so + static_cast<usize>(width) * 8u > size - pixelArrayOffset)
                {
                    return result;
                }
                std::memcpy(&result.pixels[dof], data + pixelArrayOffset + so, static_cast<usize>(width) * 8u);
            }
            result.success = true;
            return result;
        }
        else if ((bpp == 8 || bpp == 4 || bpp == 2 || bpp == 1) && compression == compressionRgb)
        {
            result.image.format = Data::PixelFormat::Indexed8;
            result.image.bitDepth = static_cast<int>(bpp);
            result.image.channels = 1;
            result.image.stride = width;
            result.pixels.resize(static_cast<usize>(width) * static_cast<usize>(absHeight));
            result.image.palette = Data::Palette{};
            result.image.palette.getValue().resize(static_cast<usize>(256u * 4u), 0);

            for (usize i = 0; i < paletteCount; ++i)
            {
                uint8 const* pe = data + paletteOffset + i * 4;
                result.image.palette.getValue()[i * 4 + 0] = pe[2];
                result.image.palette.getValue()[i * 4 + 1] = pe[1];
                result.image.palette.getValue()[i * 4 + 2] = pe[0];
                result.image.palette.getValue()[i * 4 + 3] = 255;
            }
            usize const rowStrideBits = static_cast<usize>(width) * bpp;
            usize const rowStrideBytes = ((rowStrideBits + 31u) / 32u) * 4u;
            result.rowStride = rowStrideBytes;

            for (uint32 row = 0; row < absHeight; ++row)
            {
                uint32 const srcRow = bottomUp ? (absHeight - 1u - row) : row;
                uint8 const* srow = data + pixelArrayOffset + static_cast<usize>(srcRow) * rowStrideBytes;
                uint8* drow = result.pixels.asMutablePointer() + static_cast<usize>(row) * static_cast<usize>(width);

                if (static_cast<usize>(srcRow) * rowStrideBytes + rowStrideBytes > size - pixelArrayOffset)
                {
                    return result;
                }

                if (bpp == 8)
                {
                    std::memcpy(drow, srow, static_cast<usize>(width));
                }
                else if (bpp == 4)
                {
                    for (int x = 0; x < width; ++x)
                    {
                        uint8 byte = srow[static_cast<usize>(x) / 2u];
                        drow[x] = (x % 2 == 0) ? static_cast<uint8>((byte >> 4) & 0x0F) : static_cast<uint8>(byte & 0x0F);
                    }
                }
                else if (bpp == 2)
                {
                    for (int x = 0; x < width; ++x)
                    {
                        uint8 byte = srow[static_cast<usize>(x) / 4u];
                        uint8 shift = 6u - static_cast<uint8>((x % 4) * 2);
                        drow[x] = static_cast<uint8>((byte >> shift) & 0x03);
                    }
                }
                else if (bpp == 1)
                {
                    for (int x = 0; x < width; ++x)
                    {
                        uint8 byte = srow[static_cast<usize>(x) / 8u];
                        uint8 bit = 7u - static_cast<uint8>(x % 8);
                        drow[x] = static_cast<uint8>((byte >> bit) & 1u);
                    }
                }
            }

            result.success = true;
            return result;
        }
        else if (bpp == 8 && compression == compressionRle8)
        {
            result.image.format = Data::PixelFormat::Indexed8;
            result.image.bitDepth = 8;
            result.image.channels = 1;
            result.image.stride = width;
            result.image.palette = Data::Palette{};
            result.image.palette.getValue().resize(static_cast<usize>(256u * 4u), 0);

            for (usize i = 0; i < paletteCount; ++i)
            {
                uint8 const* pe = data + paletteOffset + i * 4;
                result.image.palette.getValue()[i * 4 + 0] = pe[2];
                result.image.palette.getValue()[i * 4 + 1] = pe[1];
                result.image.palette.getValue()[i * 4 + 2] = pe[0];
                result.image.palette.getValue()[i * 4 + 3] = 255;
            }

            RleDecodeResult rleResult = decodeRle8(data, size, pixelArrayOffset, width, absHeight);
            if (!rleResult.success)
            {
                return result;
            }

            result.pixels.resize(static_cast<usize>(width) * static_cast<usize>(absHeight));
            for (uint32 row = 0; row < absHeight; ++row)
            {
                uint32 const srcRow = bottomUp ? (absHeight - 1u - row) : row;
                usize const srcOffset = static_cast<usize>(srcRow) * static_cast<usize>(width);
                usize const dstOffset = static_cast<usize>(row) * static_cast<usize>(width);
                std::memcpy(result.pixels.asMutablePointer() + dstOffset,
                           rleResult.pixels.asPointer() + srcOffset,
                           static_cast<usize>(width));
            }

            result.success = true;
            return result;
        }
        else if (bpp == 4 && compression == compressionRle4)
        {
            result.image.format = Data::PixelFormat::Indexed8;
            result.image.bitDepth = 4;
            result.image.channels = 1;
            result.image.stride = width;
            result.image.palette = Data::Palette{};
            result.image.palette.getValue().resize(static_cast<usize>(256u * 4u), 0);

            for (usize i = 0; i < paletteCount; ++i)
            {
                uint8 const* pe = data + paletteOffset + i * 4;
                result.image.palette.getValue()[i * 4 + 0] = pe[2];
                result.image.palette.getValue()[i * 4 + 1] = pe[1];
                result.image.palette.getValue()[i * 4 + 2] = pe[0];
                result.image.palette.getValue()[i * 4 + 3] = 255;
            }

            RleDecodeResult rleResult = decodeRle4(data, size, pixelArrayOffset, width, absHeight);
            if (!rleResult.success)
            {
                return result;
            }

            result.pixels.resize(static_cast<usize>(width) * static_cast<usize>(absHeight));
            for (uint32 row = 0; row < absHeight; ++row)
            {
                uint32 const srcRow = bottomUp ? (absHeight - 1u - row) : row;
                usize const srcOffset = static_cast<usize>(srcRow) * static_cast<usize>(width);
                usize const dstOffset = static_cast<usize>(row) * static_cast<usize>(width);
                std::memcpy(result.pixels.asMutablePointer() + dstOffset,
                           rleResult.pixels.asPointer() + srcOffset,
                           static_cast<usize>(width));
            }

            result.success = true;
            return result;
        }

        return result;
    }
}
