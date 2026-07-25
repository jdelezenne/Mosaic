#include "FlicImageDecoder.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Builtins/Data/Palette.hpp"
#include "Mosaic/Storage/BinaryReader.hpp"
#include "Mosaic/Storage/Stream.hpp"

#include <algorithm>
#include <cstring>
#include <limits>

namespace Mosaic::Flic
{
    bool FlicImageDecoder::readHeader(Stream& stream, Header& header)
    {
        if (!stream.canRead() || !stream.canSeek())
        {
            return false;
        }

        if (!stream.seek(0, StreamSeekOrigin::Begin))
        {
            return false;
        }

        BinaryReader reader = BinaryReader::littleEndian(stream);

        if (!reader.readUInt32(header.fileSize) ||
            !reader.readUInt16(header.magic) ||
            !reader.readUInt16(header.frames) ||
            !reader.readUInt16(header.width) ||
            !reader.readUInt16(header.height) ||
            !reader.readUInt16(header.depth) ||
            !reader.readUInt16(header.flags) ||
            !reader.readUInt32(header.speed))
        {
            return false;
        }

        if (header.magic != fliMagicNumber && header.magic != flcMagicNumber)
        {
            return false;
        }

        if (header.magic == fliMagicNumber)
        {
            if (header.speed == 0)
            {
                header.speed = defaultFliSpeed;
            }
            else
            {
                header.speed = millisecondsPerSecond * header.speed / defaultFliSpeed;
            }
        }

        if (header.magic == flcMagicNumber)
        {
            stream.seek(frameOffsetsPosition, StreamSeekOrigin::Begin);
            reader.readUInt32(header.oframe1);
            reader.readUInt32(header.oframe2);

            offsetFrame1 = static_cast<int>(header.oframe1);
            offsetFrame2 = static_cast<int>(header.oframe2);
        }

        if (header.width == 0)
        {
            header.width = defaultFliWidth;
        }
        if (header.height == 0)
        {
            header.height = defaultFliHeight;
        }

        width = static_cast<int>(header.width);
        height = static_cast<int>(header.height);
        frameCount = static_cast<int>(header.frames);

        return true;
    }

    bool FlicImageDecoder::readFrame(Stream& stream, int frameIndex, uint8* pixels, Colormap& colormap)
    {
        int64 fallbackPos = stream.getPosition();
        
        if (frameIndex == 0 && offsetFrame1 > 0)
        {
            if (!stream.seek(offsetFrame1, StreamSeekOrigin::Begin))
            {
                return false;
            }
        }
        else if (frameIndex == 1 && offsetFrame2 > 0)
        {
            if (!stream.seek(offsetFrame2, StreamSeekOrigin::Begin))
            {
                return false;
            }
        }

        BinaryReader reader = BinaryReader::littleEndian(stream);

        FrameHeader frameHeader;
        if (!reader.readUInt32(frameHeader.size) ||
            !reader.readUInt16(frameHeader.magic) ||
            !reader.readUInt16(frameHeader.chunks))
        {
            return false;
        }

        int64 frameStartPos = stream.getPosition() - 8;

        if (frameHeader.magic != fliFrameMagicNumber)
        {
            if (frameIndex == 1 && offsetFrame2 > 0)
            {
                if (!stream.seek(fallbackPos, StreamSeekOrigin::Begin))
                {
                    return false;
                }
                
                BinaryReader fallbackReader = BinaryReader::littleEndian(stream);
                
                if (!fallbackReader.readUInt32(frameHeader.size) ||
                    !fallbackReader.readUInt16(frameHeader.magic) ||
                    !fallbackReader.readUInt16(frameHeader.chunks))
                {
                    return false;
                }
                
                frameStartPos = stream.getPosition() - 8;
                
                if (frameHeader.magic != fliFrameMagicNumber)
                {
                    return false;
                }
                
                for (int i = 0; i < frameHeaderPaddingSize; ++i)
                {
                    uint8 dummy;
                    fallbackReader.readUInt8(dummy);
                }

                for (int i = 0; i < frameHeader.chunks; ++i)
                {
                    readChunk(stream, pixels, colormap);
                }

                if (!stream.seek(frameStartPos + frameHeader.size, StreamSeekOrigin::Begin))
                {
                    return false;
                }

                return true;
            }
            else
            {
                return false;
            }
        }

        for (int i = 0; i < frameHeaderPaddingSize; ++i)
        {
            uint8 dummy;
            reader.readUInt8(dummy);
        }

        for (int i = 0; i < frameHeader.chunks; ++i)
        {
            readChunk(stream, pixels, colormap);
        }

        if (!stream.seek(frameStartPos + frameHeader.size, StreamSeekOrigin::Begin))
        {
            return false;
        }

        return true;
    }

    void FlicImageDecoder::readChunk(Stream& stream, uint8* pixels, Colormap& colormap)
    {
        int64 const chunkStartPos = stream.getPosition();

        BinaryReader reader = BinaryReader::littleEndian(stream);

        ChunkHeader chunkHeader;
        if (!reader.readUInt32(chunkHeader.size) ||
            !reader.readUInt16(chunkHeader.type))
        {
            return;
        }

        switch (chunkHeader.type)
        {
            case fliColor256Chunk:
                readColorChunk(stream, colormap, false);
                break;

            case fliDeltaChunk:
                readDeltaChunk(stream, pixels);
                break;

            case fliColor64Chunk:
                readColorChunk(stream, colormap, true);
                break;

            case fliLcChunk:
                readLcChunk(stream, pixels);
                break;

            case fliBlackChunk:
                readBlackChunk(pixels);
                break;

            case fliBrunChunk:
                readBrunChunk(stream, pixels);
                break;

            case fliCopyChunk:
                readCopyChunk(stream, pixels);
                break;

            default:
                break;
        }

        stream.seek(chunkStartPos + chunkHeader.size, StreamSeekOrigin::Begin);
    }

    void FlicImageDecoder::readBlackChunk(uint8* pixels)
    {
        std::fill(pixels, pixels + width * height, static_cast<uint8>(0));
    }

    void FlicImageDecoder::readCopyChunk(Stream& stream, uint8* pixels)
    {
        if (width == defaultFliWidth && height == defaultFliHeight)
        {
            for (int y = 0; y < defaultFliHeight; ++y)
            {
                uint8* it = pixels + static_cast<ptrdiff_t>(y) * width;
                for (int x = 0; x < defaultFliWidth; ++x, ++it)
                {
                    uint8 byte;
                    if (stream.read(&byte, 1) == 1)
                    {
                        *it = byte;
                    }
                }
            }
        }
    }

    void FlicImageDecoder::readColorChunk(Stream& stream, Colormap& colormap, bool oldColorChunk)
    {
        BinaryReader reader = BinaryReader::littleEndian(stream);

        uint16 npackets;
        if (!reader.readUInt16(npackets))
        {
            return;
        }

        int i = 0;
        while (npackets-- > 0)
        {
            uint8 skip;
            if (!reader.readUInt8(skip))
            {
                return;
            }
            i += skip;

            uint8 colorCount;
            if (!reader.readUInt8(colorCount))
            {
                return;
            }
            int colors = (colorCount == 0) ? 256 : colorCount;

            for (int j = 0; j < colors && i + j < colormapSize; ++j)
            {
                Color& color = colormap[i + j];
                if (!reader.readUInt8(color.r) || !reader.readUInt8(color.g) || !reader.readUInt8(color.b))
                {
                    return;
                }

                if (oldColorChunk)
                {
                    color.r = static_cast<uint8>(255 * static_cast<int>(color.r) / 63);
                    color.g = static_cast<uint8>(255 * static_cast<int>(color.g) / 63);
                    color.b = static_cast<uint8>(255 * static_cast<int>(color.b) / 63);
                }
            }

            i += colors;
        }
    }

    void FlicImageDecoder::readBrunChunk(Stream& stream, uint8* pixels)
    {
        for (int y = 0; y < height; ++y)
        {
            uint8* it = pixels + static_cast<ptrdiff_t>(y) * width;
            int x = 0;

            uint8 npacketsByte;
            if (stream.read(&npacketsByte, 1) != 1)
            {
                return;
            }

            int npackets = (npacketsByte == 0) ? std::numeric_limits<int>::max() : static_cast<int>(npacketsByte);

            while (npackets-- > 0 && x < width)
            {
                int8 countByte;
                if (stream.read(&countByte, 1) != 1)
                {
                    return;
                }

                int count = static_cast<int>(countByte);

                if (count >= 0)
                {
                    uint8 color;
                    if (stream.read(&color, 1) != 1)
                    {
                        return;
                    }

                    while (count-- > 0 && x < width)
                    {
                        *it = color;
                        ++it;
                        ++x;
                    }
                }
                else
                {
                    while (count++ != 0 && x < width)
                    {
                        uint8 pixel;
                        if (stream.read(&pixel, 1) != 1)
                        {
                            return;
                        }
                        *it = pixel;
                        ++it;
                        ++x;
                    }
                }
            }
        }
    }

    void FlicImageDecoder::readLcChunk(Stream& stream, uint8* pixels)
    {
        BinaryReader reader = BinaryReader::littleEndian(stream);

        uint16 skipLines, nlines;
        if (!reader.readUInt16(skipLines) || !reader.readUInt16(nlines))
        {
            return;
        }

        for (int y = skipLines; y < skipLines + nlines; ++y)
        {
            if (y < 0 || y >= height)
            {
                break;
            }

            uint8* it = pixels + static_cast<ptrdiff_t>(y) * width;
            int x = 0;

            uint8 npackets;
            if (!reader.readUInt8(npackets))
            {
                return;
            }

            while (npackets-- > 0 && x < width)
            {
                uint8 skip;
                if (!reader.readUInt8(skip))
                {
                    return;
                }

                x += skip;
                it += skip;

                int8 countByte;
                if (!reader.readInt8(countByte))
                {
                    return;
                }

                int count = static_cast<int>(countByte);

                if (count >= 0)
                {
                    uint8* end = pixels + static_cast<ptrdiff_t>(height) * width;
                    while (count-- > 0 && it < end)
                    {
                        uint8 pixel;
                        if (!reader.readUInt8(pixel))
                        {
                            return;
                        }
                        *it = pixel;
                        ++it;
                        ++x;
                    }

                    if (it == end)
                    {
                        return;
                    }
                }
                else
                {
                    uint8 color;
                    if (!reader.readUInt8(color))
                    {
                        return;
                    }

                    while (count++ != 0 && x < width)
                    {
                        *it = color;
                        ++it;
                        ++x;
                    }
                }
            }
        }
    }

    void FlicImageDecoder::readDeltaChunk(Stream& stream, uint8* pixels)
    {
        BinaryReader reader = BinaryReader::littleEndian(stream);

        uint16 nlines;
        if (!reader.readUInt16(nlines))
        {
            return;
        }

        int y = 0;

        while (nlines-- > 0)
        {
            int npackets = 0;

            while (true)
            {
                int16 word;
                if (!reader.readInt16(word))
                {
                    return;
                }

                if (word < 0)
                {
                    if ((word & 0x4000) != 0)
                    {
                        y += -word;
                    }
                    else
                    {
                        if (y >= 0 && y < height)
                        {
                            uint8* it = pixels + static_cast<ptrdiff_t>(y) * width + width - 1;
                            *it = static_cast<uint8>(word & 0xff);
                        }
                    }
                }
                else
                {
                    npackets = word;
                    break;
                }
            }

            if (y >= height)
            {
                break;
            }

            int x = 0;

            while (npackets-- > 0)
            {
                uint8 skipByte;
                if (!reader.readUInt8(skipByte))
                {
                    return;
                }
                x += skipByte;

                int8 countByte;
                if (!reader.readInt8(countByte))
                {
                    return;
                }
                int count = static_cast<int>(countByte);

                if (y >= 0 && y < height && x >= 0 && x < width)
                {
                    uint8* it = pixels + static_cast<ptrdiff_t>(y) * width + x;

                    if (count >= 0)
                    {
                        while (count-- > 0 && x < width)
                        {
                            uint8 color1, color2;
                            if (!reader.readUInt8(color1) || !reader.readUInt8(color2))
                            {
                                return;
                            }

                            *it = color1;
                            ++it;
                            ++x;

                            if (x < width)
                            {
                                *it = color2;
                                ++it;
                                ++x;
                            }
                        }
                    }
                    else
                    {
                        uint8 color1, color2;
                        if (!reader.readUInt8(color1) || !reader.readUInt8(color2))
                        {
                            return;
                        }

                        while (count++ != 0 && x < width)
                        {
                            *it = color1;
                            ++it;
                            ++x;

                            if (x < width)
                            {
                                *it = color2;
                                ++it;
                                ++x;
                            }
                        }
                    }
                }
            }

            ++y;
        }
    }

    ErrorResult<Data::DecoderError> FlicImageDecoder::decode()
    {
        auto& dataSource = getSource();

        if (dataSource.stream == nullptr || !dataSource.stream->canRead())
        {
            return Data::DecoderError::InvalidData;
        }

        Header header;
        if (!readHeader(*dataSource.stream, header))
        {
            return Data::DecoderError::InvalidData;
        }

        if (width <= 0 || height <= 0 || frameCount <= 0)
        {
            return Data::DecoderError::InvalidData;
        }

        image = Mosaic::makeUnique<Data::Image>();

        frameBuffers.resize(frameCount);
        colormaps.resize(frameCount);

        for (int i = 0; i < frameCount; ++i)
        {
            frameBuffers[i].resize(static_cast<usize>(width) * static_cast<usize>(height));
            if (i > 0)
            {
                std::memcpy(frameBuffers[i].asMutablePointer(), frameBuffers[i - 1].asPointer(), static_cast<usize>(width) * static_cast<usize>(height));
                colormaps[i] = colormaps[i - 1];
            }
            else
            {
                std::fill(frameBuffers[i].asMutablePointer(), frameBuffers[i].asMutablePointer() + width * height, static_cast<uint8>(0));
            }
        }

        if (!dataSource.stream->seek(static_cast<int64>(headerSize), StreamSeekOrigin::Begin))
        {
            return Data::DecoderError::InvalidData;
        }

        Vector<uint8> currentFramePixels;
        currentFramePixels.resize(static_cast<usize>(width) * static_cast<usize>(height));

        Colormap currentColormap;

        for (int i = 0; i < frameCount; ++i)
        {
            if (!readFrame(*dataSource.stream, i, currentFramePixels.asMutablePointer(), currentColormap))
            {
                return Data::DecoderError::InvalidData;
            }

            std::memcpy(frameBuffers[i].asMutablePointer(), currentFramePixels.asPointer(), 
                       static_cast<usize>(width) * static_cast<usize>(height));

            colormaps[i] = currentColormap;

            Data::ImageFrame frame;
            frame.image.width = width;
            frame.image.height = height;
            frame.image.format = Data::PixelFormat::Indexed8;
            frame.durationMs = static_cast<int>(header.speed);

            Data::Palette palette;
            palette.format = Data::PaletteFormat::RGBA8;
            palette.colorCount = colormapSize;
            palette.data.resize(colormapSize * 4);
            for (int j = 0; j < colormapSize; ++j)
            {
                palette.data[j * 4 + 0] = currentColormap[j].r;
                palette.data[j * 4 + 1] = currentColormap[j].g;
                palette.data[j * 4 + 2] = currentColormap[j].b;
                palette.data[j * 4 + 3] = 255;
            }
            frame.image.palette = palette;

            image->frames.append(frame);
        }

        return makeSuccess<Data::DecoderError>();
    }

    Result<Data::FrameBuffer, Data::DecoderError> FlicImageDecoder::getFrameBuffer(int frameIndex) const
    {
        if (image == nullptr || frameIndex < 0 || frameIndex >= frameCount)
        {
            return Data::DecoderError::InvalidData;
        }

        Data::FrameBuffer buffer;
        buffer.width = width;
        buffer.height = height;
        buffer.stride = width;
        buffer.format = Data::PixelFormat::Indexed8;
        buffer.data = frameBuffers[frameIndex].asPointer();

        return buffer;
    }
}
