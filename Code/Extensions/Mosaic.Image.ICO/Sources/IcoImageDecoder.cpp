#include "IcoImageDecoder.hpp"
#include "BmpDib.hpp"
#include "IcoFormat.hpp"
#include "IcoImageDetector.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Ark/Collections/ByteOrder.hpp"

#include <algorithm>

namespace Mosaic
{
    namespace
    {
    }

    ErrorResult<Data::DecoderError> IcoImageDecoder::decode()
    {
        auto& source = getSource();

        int64 const length = source.stream->getLength();
        if (length <= 0)
        {
            return Data::DecoderError::InvalidData;
        }

        Vector<uint8> file;
        file.resize(static_cast<usize>(length));
        usize const got = source.stream->read(file.asMutablePointer(), file.getCount());
        if (got != file.getCount())
        {
            return Data::DecoderError::IoError;
        }

        if (!Ico::isIco(file.asPointer(), file.getCount()))
        {
            return Data::DecoderError::UnsupportedFormat;
        }

        Ico::IconDir dir = {};
        std::memcpy(&dir, file.asPointer(), std::min<usize>(sizeof(dir), file.getCount()));
        uint16 const count = dir.count;
        if (6u + static_cast<usize>(count) * 16u > file.getCount())
        {
            return Data::DecoderError::InvalidData;
        }

        struct DirEntry
        {
            uint32 size;
            uint32 offset;
            uint16 hotspotX;
            uint16 hotspotY;
            uint16 planes;
            uint16 bitCount;
            uint16 width;
            uint16 height;
            bool isPng;
        };

        Vector<DirEntry> entries;
        entries.reserve(count);
        uint16 typ = dir.type;
        for (uint16 i = 0; i < count; ++i)
        {
            usize const e = 6u + static_cast<usize>(i) * 16u;
            uint32 w = 0;
            uint32 h = 0;
            uint16 planesOrHotX = 0;
            uint16 bppOrHotY = 0;
            uint32 sizeInBytes = 0;
            uint32 offset = 0;

            if (typ == static_cast<uint16>(Ico::ResourceType::Cursor))
            {
                Ico::CursorDirEntry ce = {};
                std::memcpy(&ce, file.asPointer() + e, sizeof(ce));
                w = ce.width != 0 ? ce.width : 256u;
                h = ce.height != 0 ? ce.height : 256u;
                planesOrHotX = ce.hotspotX;
                bppOrHotY = ce.hotspotY;
                sizeInBytes = ce.bytesInRes;
                offset = ce.imageOffset;
            }
            else
            {
                Ico::IconDirEntry ie = {};
                std::memcpy(&ie, file.asPointer() + e, sizeof(ie));
                w = ie.width != 0 ? ie.width : 256u;
                h = ie.height != 0 ? ie.height : 256u;
                planesOrHotX = ie.planes;
                bppOrHotY = ie.bitCount;
                sizeInBytes = ie.bytesInRes;
                offset = ie.imageOffset;
            }

            bool png = false;
            if (offset + 8 <= file.getCount())
            {
                uint8 const* p = file.asPointer() + offset;
                png = (p[0] == 0x89 && p[1] == 'P' && p[2] == 'N' && p[3] == 'G' && p[4] == 0x0D && p[5] == 0x0A && p[6] == 0x1A && p[7] == 0x0A);
            }

            DirEntry d{sizeInBytes, offset, 0, 0, planesOrHotX, bppOrHotY, (uint16)w, (uint16)h, png};
            if (typ == 2)
            {
                d.hotspotX = planesOrHotX;
                d.hotspotY = bppOrHotY;
            }
            entries.append(d);
        }

        Ark::Collections::Slice<uint8 const> const fileBytes(file.asPointer(), file.getCount());
        uint16 const entriesType = Ark::ByteSwap::loadUInt16LE(fileBytes.subslice(2));
        bool const isCursor = (entriesType == 2);

        Vector<Data::ImageBuffer> parsedImages;
        Vector<std::pair<int, int>> hotspots;
        parsedImages.reserve(entries.getCount());
        hotspots.reserve(entries.getCount());

        for (auto const& entry : entries)
        {
            if (entry.offset >= file.getCount())
            {
                continue;
            }

            uint8 const* entryData = file.asPointer() + entry.offset;
            usize const entrySize = std::min<usize>(entry.size, file.getCount() - entry.offset);
            if (entry.isPng)
            {
                continue;
            }

            if (entrySize < 40)
            {
                continue;
            }

            Ark::Collections::Slice<uint8 const> const entryBytes(entryData, entrySize);

            uint32 const headerSize = Ark::ByteSwap::loadUInt32LE(entryBytes.subslice(0));

            constexpr uint32 coreHeaderSize = 12u;
            constexpr uint32 infoHeaderSize = 40u;
            constexpr uint32 infoHeaderV2Size = 52u;
            constexpr uint32 infoHeaderV3Size = 56u;
            constexpr uint32 infoHeaderV4Size = 108u;
            constexpr uint32 infoHeaderV5Size = 124u;
            constexpr uint32 compressionRgb = 0u;
            constexpr uint32 compressionBitfields = 3u;

            if (headerSize < 12 || headerSize > entrySize)
            {
                continue;
            }

            int32 biWidth = 0;
            int32 biHeight = 0;
            uint16 biPlanes = 0;
            uint16 biBitCount = 0;
            uint32 biCompression = 0;
            [[maybe_unused]] uint32 biImageSize = 0;
            uint32 biColorsUsed = 0;
            [[maybe_unused]] uint32 redMask = 0;
            [[maybe_unused]] uint32 greenMask = 0;
            [[maybe_unused]] uint32 blueMask = 0;
            [[maybe_unused]] uint32 alphaMask = 0;

            if (headerSize == coreHeaderSize)
            {
                uint16 w = Ark::ByteSwap::loadUInt16LE(entryBytes.subslice(4));
                uint16 h = Ark::ByteSwap::loadUInt16LE(entryBytes.subslice(6));
                biWidth = static_cast<int32>(w);
                biHeight = static_cast<int32>(h);
                biPlanes = Ark::ByteSwap::loadUInt16LE(entryBytes.subslice(8));
                biBitCount = Ark::ByteSwap::loadUInt16LE(entryBytes.subslice(10));
                biCompression = compressionRgb;
                biImageSize = 0;
                biColorsUsed = 0;
            }
            else if (
                headerSize == infoHeaderSize ||
                headerSize == infoHeaderV2Size ||
                headerSize == infoHeaderV3Size ||
                headerSize == infoHeaderV4Size ||
                headerSize == infoHeaderV5Size)
            {
                biWidth = static_cast<int32>(Ark::ByteSwap::loadUInt32LE(entryBytes.subslice(4)));
                biHeight = static_cast<int32>(Ark::ByteSwap::loadUInt32LE(entryBytes.subslice(8)));
                biPlanes = Ark::ByteSwap::loadUInt16LE(entryBytes.subslice(12));
                biBitCount = Ark::ByteSwap::loadUInt16LE(entryBytes.subslice(14));
                biCompression = Ark::ByteSwap::loadUInt32LE(entryBytes.subslice(16));
                biImageSize = Ark::ByteSwap::loadUInt32LE(entryBytes.subslice(20));
                biColorsUsed = Ark::ByteSwap::loadUInt32LE(entryBytes.subslice(32));

                if (headerSize >= 52u)
                {
                    redMask = Ark::ByteSwap::loadUInt32LE(entryBytes.subslice(40));
                    greenMask = Ark::ByteSwap::loadUInt32LE(entryBytes.subslice(44));
                    blueMask = Ark::ByteSwap::loadUInt32LE(entryBytes.subslice(48));

                    if (headerSize >= 56u)
                    {
                        alphaMask = Ark::ByteSwap::loadUInt32LE(entryBytes.subslice(52));
                    }
                }
            }
            else
            {
                continue;
            }

            if (biPlanes != 1 || biWidth <= 0 || biHeight == 0)
            {
                continue;
            }

            uint32 const dibHeight = static_cast<uint32>(biHeight);
            uint32 const colorHeight = dibHeight / 2u;

            usize const headerSizeU = static_cast<usize>(headerSize);
            if (headerSizeU > entrySize)
            {
                continue;
            }

            usize paletteCount = 0;
            usize paletteOffset = headerSizeU;
            if (headerSize == infoHeaderSize && biCompression == compressionBitfields)
            {
                usize masksSize = 12u;
                if (paletteOffset + 16u <= entrySize)
                {
                    masksSize = 16u;
                }

                paletteOffset += masksSize;
                if (biBitCount == 32)
                {
                    redMask = Ark::ByteSwap::loadUInt32LE(entryBytes.subslice(40));
                    greenMask = Ark::ByteSwap::loadUInt32LE(entryBytes.subslice(44));
                    blueMask = Ark::ByteSwap::loadUInt32LE(entryBytes.subslice(48));

                    if (headerSizeU + 16u <= entrySize)
                    {
                        alphaMask = Ark::ByteSwap::loadUInt32LE(entryBytes.subslice(52));
                    }
                }
            }

            if (biBitCount <= 8)
            {
                paletteCount = (biColorsUsed != 0u) ? biColorsUsed : (1u << biBitCount);
                if (paletteOffset + paletteCount * 4 > entrySize)
                {
                    continue;
                }
            }
            usize const pixelArrayOffset = paletteOffset + paletteCount * 4;
            if (pixelArrayOffset >= entrySize)
            {
                continue;
            }

            bool const bottomUp = true;

            Mosaic::Bmp::BmpDibResult dib = Mosaic::Bmp::decodeBmpDib(entryData, entrySize, Ark::Option<uint32>{colorHeight});
            if (dib.success)
            {
                Data::ImageBuffer out = std::move(dib.image);
                Vector<uint8> pixels = std::move(dib.pixels);

                out.height = static_cast<int>(colorHeight);
                if (out.format == Data::PixelFormat::BGRA8)
                {
                    out.format = Data::PixelFormat::RGBA8;

                    for (uint32 row = 0; row < colorHeight; ++row)
                    {
                        uint8* drow = pixels.asMutablePointer() + static_cast<usize>(row) * static_cast<usize>(out.width) * 4u;
                        for (int x = 0; x < out.width; ++x)
                        {
                            uint8 b = drow[static_cast<usize>(x) * 4u + 0];
                            uint8 g = drow[static_cast<usize>(x) * 4u + 1];
                            uint8 r = drow[static_cast<usize>(x) * 4u + 2];
                            uint8 a = drow[static_cast<usize>(x) * 4u + 3];
                            drow[static_cast<usize>(x) * 4u + 0] = r;
                            drow[static_cast<usize>(x) * 4u + 1] = g;
                            drow[static_cast<usize>(x) * 4u + 2] = b;
                            drow[static_cast<usize>(x) * 4u + 3] = a;
                        }
                    }
                }
                else if (out.format == Data::PixelFormat::BGR8)
                {
                    Vector<uint8> rgba;
                    rgba.resize(static_cast<usize>(out.width) * static_cast<usize>(colorHeight) * 4u);

                    for (uint32 row = 0; row < colorHeight; ++row)
                    {
                        uint8 const* srow = pixels.asPointer() + static_cast<usize>(row) * static_cast<usize>(out.width) * 3u;
                        uint8* drow = rgba.asMutablePointer() + static_cast<usize>(row) * static_cast<usize>(out.width) * 4u;
                        for (int x = 0; x < out.width; ++x)
                        {
                            uint8 b = srow[static_cast<usize>(x) * 3u + 0];
                            uint8 g = srow[static_cast<usize>(x) * 3u + 1];
                            uint8 r = srow[static_cast<usize>(x) * 3u + 2];
                            drow[static_cast<usize>(x) * 4u + 0] = r;
                            drow[static_cast<usize>(x) * 4u + 1] = g;
                            drow[static_cast<usize>(x) * 4u + 2] = b;
                            drow[static_cast<usize>(x) * 4u + 3] = 255;
                        }
                    }

                    pixels = std::move(rgba);
                    out.format = Data::PixelFormat::RGBA8;
                    out.channels = 4;
                    out.stride = out.width * 4;
                    out.bitDepth = 8;
                }
                else if (out.format == Data::PixelFormat::Indexed8)
                {
                    Vector<uint8> rgba;
                    rgba.resize(static_cast<usize>(out.width) * static_cast<usize>(colorHeight) * 4u);

                    for (uint32 row = 0; row < colorHeight; ++row)
                    {
                        uint8 const* srow = pixels.asPointer() + static_cast<usize>(row) * static_cast<usize>(out.width);
                        uint8* drow = rgba.asMutablePointer() + static_cast<usize>(row) * static_cast<usize>(out.width) * 4u;
                        for (int x = 0; x < out.width; ++x)
                        {
                            uint8 idx = srow[static_cast<usize>(x)];
                            usize pi = static_cast<usize>(idx) * 4u;
                            uint8 b = (out.palette.hasValue() && out.palette.getValue().getCount() > pi + 2) ? out.palette.getValue()[pi + 0] : 0;
                            uint8 g = (out.palette.hasValue() && out.palette.getValue().getCount() > pi + 2) ? out.palette.getValue()[pi + 1] : 0;
                            uint8 r = (out.palette.hasValue() && out.palette.getValue().getCount() > pi + 2) ? out.palette.getValue()[pi + 2] : 0;
                            drow[static_cast<usize>(x) * 4u + 0] = r;
                            drow[static_cast<usize>(x) * 4u + 1] = g;
                            drow[static_cast<usize>(x) * 4u + 2] = b;
                            drow[static_cast<usize>(x) * 4u + 3] = 255;
                        }
                    }

                    pixels = std::move(rgba);
                    out.palette = nilOption;
                    out.format = Data::PixelFormat::RGBA8;
                    out.channels = 4;
                    out.stride = out.width * 4;
                    out.bitDepth = 8;
                }

                usize const maskOffset = dib.pixelArrayOffset + dib.rowStride * static_cast<usize>(colorHeight);
                usize const maskStride = ((static_cast<usize>(out.width) + 31u) / 32u) * 4u;

                if (maskOffset + maskStride * static_cast<usize>(colorHeight) <= entrySize)
                {
                    for (uint32 row = 0; row < colorHeight; ++row)
                    {
                        uint32 srcRow = bottomUp ? (colorHeight - 1u - row) : row;
                        uint8 const* mrow = entryData + maskOffset + static_cast<usize>(srcRow) * maskStride;
                        uint8* drow = pixels.asMutablePointer() + static_cast<usize>(row) * static_cast<usize>(out.width) * 4u;
                        for (int x = 0; x < out.width; ++x)
                        {
                            usize byteIndex = static_cast<usize>(x) / 8u;
                            uint8 bit = static_cast<uint8>(7u - (static_cast<uint8>(x) & 7u));
                            bool masked = ((mrow[byteIndex] >> bit) & 1u) != 0u;

                            if (masked)
                            {
                                drow[static_cast<usize>(x) * 4u + 3] = 0;
                            }
                        }
                    }
                }

                parsedImages.append(std::move(out));
                imagePixelBuffers.append(std::move(pixels));

                if (isCursor)
                {
                    hotspots.appendMake(entry.hotspotX, entry.hotspotY);
                }
                continue;
            }

            // DIB decoding failed; skip this entry
            continue;
        }

        if (parsedImages.isEmpty())
        {
            return Data::DecoderError::InvalidData;
        }

        image = Mosaic::makeUnique<Data::Image>();
        image->frames.reserve(parsedImages.getCount());

        for (usize i = 0; i < parsedImages.getCount(); ++i)
        {
            Data::ImageFrame imageFrame;
            imageFrame.image = parsedImages[i];

            if (isCursor && i < hotspots.getCount())
            {
                Data::Hotspot hs;
                hs.x = hotspots[i].first;
                hs.y = hotspots[i].second;
                imageFrame.hotspot = Ark::Option<Data::Hotspot>{hs};
            }

            image->frames.append(std::move(imageFrame));
        }

        return makeSuccess<Data::DecoderError>();
    }

    Result<Data::FrameBuffer, Data::DecoderError> IcoImageDecoder::getFrameBuffer(int frameIndex) const
    {
        if (image == nullptr)
        {
            return Data::DecoderError::InvalidData;
        }

        if (frameIndex < 0 || static_cast<usize>(frameIndex) >= image->frames.getCount())
        {
            return Data::DecoderError::InvalidData;
        }

        auto const& imageBuffer = image->frames[static_cast<usize>(frameIndex)].image;

        Data::FrameBuffer frameBuffer;
        frameBuffer.width = imageBuffer.width;
        frameBuffer.height = imageBuffer.height;
        frameBuffer.stride = imageBuffer.stride;
        frameBuffer.format = imageBuffer.format;
        frameBuffer.data = imagePixelBuffers[static_cast<usize>(frameIndex)].asPointer();

        return frameBuffer;
    }
}
