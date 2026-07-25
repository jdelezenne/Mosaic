#include "AsepriteImageDecoder.hpp"
#include "AsepriteFormat.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Ark/Collections/ByteOrder.hpp"
#include "Mosaic/Storage/BinaryReader.hpp"
#include "Mosaic/Storage/MemoryStream.hpp"

#include <cstring>

#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4127)
#pragma warning(disable : 4244)
#pragma warning(disable : 4267)
#endif

#include <zlib.h>

#ifdef _MSC_VER
#pragma warning(pop)
#endif

namespace Mosaic::Aseprite
{
    struct CelData
    {
        uint16 layerIndex = 0;
        int16 x = 0;
        int16 y = 0;
        uint8 opacity = 255;
        uint16 celType = 0;
        uint16 width = 0;
        uint16 height = 0;
        Vector<uint8> pixels;
    };

    static bool readHeader(Stream& stream, AsepriteHeader& header)
    {
        BinaryReader reader(stream, Ark::ByteOrder::LittleEndian);

        if (!reader.readUInt32(header.fileSize))
        {
            return false;
        }

        if (!reader.readUInt16(header.magic))
        {
            return false;
        }

        if (!reader.readUInt16(header.frames))
        {
            return false;
        }

        if (!reader.readUInt16(header.width))
        {
            return false;
        }

        if (!reader.readUInt16(header.height))
        {
            return false;
        }

        if (!reader.readUInt16(header.depth))
        {
            return false;
        }

        if (!reader.readUInt32(header.flags))
        {
            return false;
        }

        if (!reader.readUInt16(header.speed))
        {
            return false;
        }

        if (!reader.readUInt32(header.next))
        {
            return false;
        }

        if (!reader.readUInt32(header.frit))
        {
            return false;
        }

        if (!reader.readUInt8(header.transparentIndex))
        {
            return false;
        }

        if (!reader.readBytes(header.ignore, 3))
        {
            return false;
        }

        if (!reader.readUInt16(header.ncolors))
        {
            return false;
        }

        if (!reader.readUInt8(header.pixelWidth))
        {
            return false;
        }

        if (!reader.readUInt8(header.pixelHeight))
        {
            return false;
        }

        if (!reader.readInt16(header.gridX))
        {
            return false;
        }

        if (!reader.readInt16(header.gridY))
        {
            return false;
        }

        if (!reader.readUInt16(header.gridWidth))
        {
            return false;
        }

        if (!reader.readUInt16(header.gridHeight))
        {
            return false;
        }

        if (!reader.readBytes(header.future, 84))
        {
            return false;
        }

        return header.magic == AseFileMagic && header.width > 0 && header.height > 0;
    }

    static bool readString(uint8 const* data, usize size, usize& offset, String& outString)
    {
        if (offset + 2 > size)
        {
            return false;
        }

        Ark::Collections::Slice<uint8 const> const chunk(data, size);

        uint16 const length = Ark::ByteSwap::loadUInt16LE(chunk.subslice(offset));
        offset += 2;

        if (offset + length > size)
        {
            return false;
        }

        outString = String(reinterpret_cast<char const*>(data + offset), length);
        offset += length;
        return true;
    }

    static bool readPaletteChunk(uint8 const* data, usize size, usize& offset, Data::Palette& palette)
    {
        if (offset + 20 > size)
        {
            return false;
        }

        Ark::Collections::Slice<uint8 const> const chunk(data, size);

        uint32 const newPaletteSize = Ark::ByteSwap::loadUInt32LE(chunk.subslice(offset));
        offset += 4;
        uint32 const firstColorIndex = Ark::ByteSwap::loadUInt32LE(chunk.subslice(offset));
        offset += 4;
        uint32 const lastColorIndex = Ark::ByteSwap::loadUInt32LE(chunk.subslice(offset));
        offset += 4;
        offset += 8;

        if (newPaletteSize == 0 || lastColorIndex < firstColorIndex)
        {
            return false;
        }

        palette.format = Data::PaletteFormat::RGBA8;
        palette.colorCount = newPaletteSize;
        palette.data.resize(static_cast<usize>(newPaletteSize) * 4u, 0);

        uint32 const entryCount = lastColorIndex - firstColorIndex + 1;
        for (uint32 i = 0; i < entryCount; ++i)
        {
            if (offset + 6 > size)
            {
                return false;
            }

            uint16 const flags = Ark::ByteSwap::loadUInt16LE(chunk.subslice(offset));
            offset += 2;

            uint32 const colorIndex = firstColorIndex + i;
            if (colorIndex >= newPaletteSize)
            {
                return false;
            }

            palette.data[colorIndex * 4 + 0] = data[offset + 0];
            palette.data[colorIndex * 4 + 1] = data[offset + 1];
            palette.data[colorIndex * 4 + 2] = data[offset + 2];
            palette.data[colorIndex * 4 + 3] = data[offset + 3];
            offset += 4;

            if ((flags & 1) != 0)
            {
                String colorName;
                if (!readString(data, size, offset, colorName))
                {
                    return false;
                }
            }
        }

        return true;
    }

    static bool decompressZlib(uint8 const* compressedData, usize compressedSize, Vector<uint8>& output, usize expectedSize)
    {
        output.resize(expectedSize);

        z_stream stream;
        std::memset(&stream, 0, sizeof(stream));
        stream.next_in = const_cast<Bytef*>(compressedData);
        stream.avail_in = static_cast<uInt>(compressedSize);
        stream.next_out = output.asMutablePointer();
        stream.avail_out = static_cast<uInt>(expectedSize);

        if (inflateInit(&stream) != Z_OK)
        {
            return false;
        }

        int const result = inflate(&stream, Z_FINISH);
        inflateEnd(&stream);

        return result == Z_STREAM_END && stream.total_out == expectedSize;
    }

    static bool readCelChunk(uint8 const* data, usize size, usize& offset, CelData& cel, uint16 depth)
    {
        if (offset + 16 > size)
        {
            return false;
        }

        Ark::Collections::Slice<uint8 const> const chunk(data, size);

        cel.layerIndex = Ark::ByteSwap::loadUInt16LE(chunk.subslice(offset));
        offset += 2;
        cel.x = static_cast<int16>(Ark::ByteSwap::loadUInt16LE(chunk.subslice(offset)));
        offset += 2;
        cel.y = static_cast<int16>(Ark::ByteSwap::loadUInt16LE(chunk.subslice(offset)));
        offset += 2;
        cel.opacity = data[offset];
        offset += 1;
        cel.celType = Ark::ByteSwap::loadUInt16LE(chunk.subslice(offset));
        offset += 2;
        offset += 7;

        if (cel.celType == AseFileRawCel || cel.celType == AseFileCompressedCel)
        {
            if (offset + 4 > size)
            {
                return false;
            }

            cel.width = Ark::ByteSwap::loadUInt16LE(chunk.subslice(offset));
            offset += 2;
            cel.height = Ark::ByteSwap::loadUInt16LE(chunk.subslice(offset));
            offset += 2;

            if (cel.width == 0 || cel.height == 0)
            {
                return true;
            }

            usize const bytesPerPixel = depth / 8u;
            usize const expectedSize = static_cast<usize>(cel.width) * static_cast<usize>(cel.height) * bytesPerPixel;
            usize const remainingSize = size - offset;

            if (cel.celType == AseFileRawCel)
            {
                if (remainingSize < expectedSize)
                {
                    return false;
                }

                cel.pixels.resize(expectedSize);
                std::memcpy(cel.pixels.asMutablePointer(), data + offset, expectedSize);
                offset += expectedSize;
            }
            else if (cel.celType == AseFileCompressedCel)
            {
                if (!decompressZlib(data + offset, remainingSize, cel.pixels, expectedSize))
                {
                    return false;
                }
                offset += remainingSize;
            }
        }
        else if (cel.celType == AseFileLinkCel)
        {
            if (offset + 2 > size)
            {
                return false;
            }
            offset += 2;
        }

        return true;
    }

    static void convertIndexedToRgba(CelData const& cel, Data::Palette const& palette, uint8* dest, int destWidth, int destHeight, int destStride)
    {
        for (int y = 0; y < cel.height && cel.y + y < destHeight; ++y)
        {
            for (int x = 0; x < cel.width && cel.x + x < destWidth; ++x)
            {
                uint8 const index = cel.pixels[static_cast<usize>(y) * static_cast<usize>(cel.width) + static_cast<usize>(x)];
                int const destX = cel.x + x;
                int const destY = cel.y + y;
                uint8* pixel = dest + static_cast<ptrdiff_t>(destY) * static_cast<ptrdiff_t>(destStride) + static_cast<ptrdiff_t>(destX) * 4;

                if (index < palette.colorCount)
                {
                    pixel[0] = palette.data[index * 4 + 0];
                    pixel[1] = palette.data[index * 4 + 1];
                    pixel[2] = palette.data[index * 4 + 2];
                    pixel[3] = palette.data[index * 4 + 3];
                }
            }
        }
    }

    static void convertGrayscaleToRgba(CelData const& cel, uint8* dest, int destWidth, int destHeight, int destStride)
    {
        for (int y = 0; y < cel.height && cel.y + y < destHeight; ++y)
        {
            for (int x = 0; x < cel.width && cel.x + x < destWidth; ++x)
            {
                usize const srcOffset = (static_cast<usize>(y) * static_cast<usize>(cel.width) + static_cast<usize>(x)) * 2u;
                uint8 const value = cel.pixels[srcOffset];
                uint8 const alpha = cel.pixels[srcOffset + 1];

                int const destX = cel.x + x;
                int const destY = cel.y + y;
                uint8* pixel = dest + static_cast<ptrdiff_t>(destY) * static_cast<ptrdiff_t>(destStride) + static_cast<ptrdiff_t>(destX) * 4;

                pixel[0] = value;
                pixel[1] = value;
                pixel[2] = value;
                pixel[3] = alpha;
            }
        }
    }

    static void convertRgbaToRgba(CelData const& cel, uint8* dest, int destWidth, int destHeight, int destStride)
    {
        for (int y = 0; y < cel.height && cel.y + y < destHeight; ++y)
        {
            for (int x = 0; x < cel.width && cel.x + x < destWidth; ++x)
            {
                usize const srcOffset = (static_cast<usize>(y) * static_cast<usize>(cel.width) + static_cast<usize>(x)) * 4u;
                int const destX = cel.x + x;
                int const destY = cel.y + y;
                uint8* pixel = dest + static_cast<ptrdiff_t>(destY) * static_cast<ptrdiff_t>(destStride) + static_cast<ptrdiff_t>(destX) * 4;

                pixel[0] = cel.pixels[srcOffset + 0];
                pixel[1] = cel.pixels[srcOffset + 1];
                pixel[2] = cel.pixels[srcOffset + 2];
                pixel[3] = cel.pixels[srcOffset + 3];
            }
        }
    }

    ErrorResult<Data::DecoderError> AsepriteImageDecoder::decode()
    {
        if (image != nullptr)
        {
            return makeSuccess<Data::DecoderError>();
        }

        auto& source = getSource();
        auto s = source.stream;
        if (s == nullptr || s->canRead() == false)
        {
            return Data::DecoderError::InvalidData;
        }

        int64 const length = s->getLength();
        if (length <= 0 || length < static_cast<int64>(sizeof(AsepriteHeader)))
        {
            return Data::DecoderError::InvalidData;
        }

        Vector<uint8> data;
        data.resize(static_cast<usize>(length));
        usize const readBytes = s->read(data.asMutablePointer(), data.getCount());

        if (readBytes != data.getCount())
        {
            return Data::DecoderError::IoError;
        }

        if (!hasAsepriteSignature(data.asPointer(), data.getCount()))
        {
            return Data::DecoderError::UnsupportedFormat;
        }

        MemoryStream memStream(data);
        AsepriteHeader header;
        if (!readHeader(memStream, header))
        {
            return Data::DecoderError::InvalidData;
        }

        if (header.width == 0 || header.height == 0 || header.frames == 0)
        {
            return Data::DecoderError::InvalidData;
        }

        usize const bytesPerPixel = header.depth / 8u;
        if (bytesPerPixel == 0)
        {
            return Data::DecoderError::UnsupportedFormat;
        }

        image = Mosaic::makeUnique<Data::Image>();
        Data::Palette palette;

        if (header.depth == static_cast<uint16>(ColorDepth::Indexed))
        {
            palette.format = Data::PaletteFormat::RGBA8;
            palette.colorCount = (header.ncolors == 0) ? 256 : header.ncolors;
            palette.data.resize(palette.colorCount * 4, 0);
        }

        usize const pixelCount = static_cast<usize>(header.width) * static_cast<usize>(header.height);
        usize const framePixelBytes = pixelCount * 4;

        usize offset = sizeof(AsepriteHeader);
        Ark::Collections::Slice<uint8 const> const fileBytes(data.asPointer(), data.getCount());
        for (uint16 frameIdx = 0; frameIdx < header.frames && offset < data.getCount(); ++frameIdx)
        {
            if (offset + sizeof(AsepriteFrameHeader) > data.getCount())
            {
                break;
            }

            usize const frameStart = offset;
            
            AsepriteFrameHeader frameHeader;
            usize frameHeaderOffset = offset;
            frameHeader.size = Ark::ByteSwap::loadUInt32LE(fileBytes.subslice(frameHeaderOffset));
            frameHeaderOffset += 4;
            frameHeader.magic = Ark::ByteSwap::loadUInt16LE(fileBytes.subslice(frameHeaderOffset));
            frameHeaderOffset += 2;
            frameHeader.oldChunks = Ark::ByteSwap::loadUInt16LE(fileBytes.subslice(frameHeaderOffset));
            frameHeaderOffset += 2;
            frameHeader.duration = Ark::ByteSwap::loadUInt16LE(fileBytes.subslice(frameHeaderOffset));
            frameHeaderOffset += 2;
            frameHeaderOffset += 2;
            frameHeader.chunks = Ark::ByteSwap::loadUInt32LE(fileBytes.subslice(frameHeaderOffset));

            if (frameHeader.magic != AseFrameMagic)
            {
                break;
            }

            offset += sizeof(AsepriteFrameHeader);

            Vector<uint8> framePixels;
            framePixels.resize(framePixelBytes, 0);

            uint32 const numChunks = (frameHeader.chunks == 0) ? frameHeader.oldChunks : frameHeader.chunks;

            for (uint32 chunkIdx = 0; chunkIdx < numChunks && offset < data.getCount(); ++chunkIdx)
            {
                if (offset + 6 > data.getCount())
                {
                    break;
                }

                uint32 const chunkSize = Ark::ByteSwap::loadUInt32LE(fileBytes.subslice(offset));
                uint16 const chunkType = Ark::ByteSwap::loadUInt16LE(fileBytes.subslice(offset + 4));

                if (chunkSize < 6 || offset + chunkSize > data.getCount())
                {
                    break;
                }

                usize chunkDataOffset = offset + 6;
                usize const chunkDataEnd = offset + chunkSize;

                if (chunkType == AseFileChunkPalette)
                {
                    readPaletteChunk(data.asPointer(), chunkDataEnd, chunkDataOffset, palette);
                }
                else if (chunkType == AseFileChunkCel)
                {
                    CelData cel;
                    if (readCelChunk(data.asPointer(), chunkDataEnd, chunkDataOffset, cel, header.depth))
                    {
                        if (header.depth == static_cast<uint16>(ColorDepth::Indexed))
                        {
                            convertIndexedToRgba(cel, palette, framePixels.asMutablePointer(), header.width, header.height, header.width * 4);
                        }
                        else if (header.depth == static_cast<uint16>(ColorDepth::Grayscale))
                        {
                            convertGrayscaleToRgba(cel, framePixels.asMutablePointer(), header.width, header.height, header.width * 4);
                        }
                        else if (header.depth == static_cast<uint16>(ColorDepth::Rgba))
                        {
                            convertRgbaToRgba(cel, framePixels.asMutablePointer(), header.width, header.height, header.width * 4);
                        }
                    }
                }

                offset += chunkSize;
            }

            for (usize i = 0; i < framePixels.getCount(); ++i)
            {
                imageBuffer.append(framePixels[i]);
            }

            Data::ImageFrame meta;
            meta.image.width = header.width;
            meta.image.height = header.height;
            meta.image.format = Data::PixelFormat::RGBA8;
            meta.image.stride = header.width * 4;
            meta.durationMs = frameHeader.duration;
            if (header.depth == static_cast<uint16>(ColorDepth::Indexed))
            {
                meta.image.palette = palette;
            }
            image->frames.append(meta);

            offset = frameStart + frameHeader.size;
        }

        return makeSuccess<Data::DecoderError>();
    }

    Result<Data::FrameBuffer, Data::DecoderError> AsepriteImageDecoder::getFrameBuffer(int frameIndex) const
    {
        if (image == nullptr || frameIndex < 0 || frameIndex >= static_cast<int>(image->frames.getCount()))
        {
            return makeError(Data::DecoderError::InvalidData);
        }

        auto const& img = image->frames[frameIndex].image;
        usize const framePixelBytes = static_cast<usize>(img.width) * static_cast<usize>(img.height) * 4;
        usize const frameOffset = static_cast<usize>(frameIndex) * framePixelBytes;

        if (frameOffset + framePixelBytes > imageBuffer.getCount())
        {
            return makeError(Data::DecoderError::InvalidData);
        }

        Data::FrameBuffer fb;
        fb.width = img.width;
        fb.height = img.height;
        fb.stride = img.stride;
        fb.format = img.format;
        fb.data = imageBuffer.asPointer() + frameOffset;
        return Result<Data::FrameBuffer, Data::DecoderError>(fb);
    }
}

