#include "FlicImageEncoder.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Data/ImageDecoder.hpp"
#include "Mosaic/Storage/BinaryWriter.hpp"
#include "Mosaic/Storage/Stream.hpp"

#include <cstring>

namespace Mosaic::Flic
{
    namespace
    {
        template<typename Iterator>
        int countConsecutiveValues(Iterator begin, Iterator end)
        {
            Iterator prev = nullptr;
            int same = 0;
            for (Iterator it = begin; it != end; prev = it, ++it)
            {
                if (prev == nullptr || *prev == *it)
                {
                    ++same;
                }
                else
                {
                    break;
                }
            }
            return same;
        }

        template<typename Iterator>
        int countMaxConsecutiveValues(Iterator begin, Iterator end, Iterator* maxStart)
        {
            Iterator prev = nullptr;
            Iterator curStart = nullptr;
            *maxStart = nullptr;
            int maxCount = 0;
            int same = 0;
            for (Iterator it = begin; it != end; prev = it, ++it)
            {
                if (prev == nullptr || *prev == *it)
                {
                    if (curStart == nullptr)
                    {
                        curStart = it;
                    }

                    ++same;
                    if (maxCount < same)
                    {
                        maxCount = same;
                        *maxStart = curStart;
                    }
                }
                else
                {
                    same = 0;
                    curStart = nullptr;
                }
            }
            return maxCount;
        }

        template<typename Iterator1, typename Iterator2>
        int countMaxConsecutiveEqualValues(Iterator1 begin1, Iterator1 end1, Iterator2 begin2, Iterator2 end2, Iterator2* maxStart)
        {
            Iterator1 it1 = begin1;
            Iterator2 it2 = begin2;
            Iterator2 curStart = nullptr;
            *maxStart = nullptr;
            int maxCount = 0;
            int same = 0;
            for (; it1 != end1 && it2 != end2; ++it1, ++it2)
            {
                if (*it1 == *it2)
                {
                    if (curStart == nullptr)
                    {
                        curStart = it2;
                    }

                    ++same;
                    if (maxCount < same)
                    {
                        maxCount = same;
                        *maxStart = curStart;
                    }
                }
                else
                {
                    same = 0;
                    curStart = nullptr;
                }
            }
            return maxCount;
        }
    }

    void FlicImageEncoder::writeColorChunk(Stream& stream, Colormap const& colormap)
    {
        BinaryWriter writer = BinaryWriter::littleEndian(stream);

        int64 const chunkBeginPos = stream.getPosition();
        writer.writeUInt32(0);
        writer.writeUInt16(0);
        writer.writeUInt16(0);

        int npackets = 0;
        int skip = 0;
        for (int i = 0; i < colormapSize;)
        {
            if (frameCount == 0 || prevColormap[i] != colormap[i])
            {
                int ncolors;
                if (frameCount == 0)
                {
                    ncolors = 256;
                }
                else
                {
                    ncolors = 1;
                    for (int j = i + 1; j < colormapSize; ++j)
                    {
                        if (prevColormap[j] != colormap[j])
                        {
                            ++ncolors;
                        }
                    }
                }

                ++npackets;
                writer.writeUInt8(static_cast<uint8>(skip));
                writer.writeUInt8(ncolors == 256 ? 0 : static_cast<uint8>(ncolors));

                for (int j = i; j < i + ncolors && j < colormapSize; ++j)
                {
                    Color const& a = colormap[j];
                    writer.writeUInt8(a.r);
                    writer.writeUInt8(a.g);
                    writer.writeUInt8(a.b);
                }

                i += ncolors;
                skip = 0;
            }
            else
            {
                ++skip;
                ++i;
            }
        }

        int64 chunkEndPos = stream.getPosition();
        if ((chunkEndPos != 0) && ((chunkEndPos - chunkBeginPos) & 1))
        {
            ++chunkEndPos;
        }

        stream.seek(chunkBeginPos, StreamSeekOrigin::Begin);
        writer.writeUInt32(static_cast<uint32>(chunkEndPos - chunkBeginPos));
        writer.writeUInt16(fliColor256Chunk);
        writer.writeUInt16(static_cast<uint16>(npackets));
        stream.seek(chunkEndPos, StreamSeekOrigin::Begin);

        prevColormap = colormap;
    }

    void FlicImageEncoder::writeBrunChunk(Stream& stream, uint8 const* pixels)
    {
        BinaryWriter writer = BinaryWriter::littleEndian(stream);

        int64 const chunkBeginPos = stream.getPosition();
        writer.writeUInt32(0);
        writer.writeUInt16(fliBrunChunk);

        for (int y = 0; y < height; ++y)
        {
            writeBrunLineChunk(stream, pixels, y);
        }

        int64 chunkEndPos = stream.getPosition();
        if ((chunkEndPos != 0) && ((chunkEndPos - chunkBeginPos) & 1))
        {
            ++chunkEndPos;
        }

        stream.seek(chunkBeginPos, StreamSeekOrigin::Begin);
        writer.writeUInt32(static_cast<uint32>(chunkEndPos - chunkBeginPos));
        stream.seek(chunkEndPos, StreamSeekOrigin::Begin);
    }

    void FlicImageEncoder::writeBrunLineChunk(Stream& stream, uint8 const* pixels, int y)
    {
        BinaryWriter writer = BinaryWriter::littleEndian(stream);

        int64 const npacketsPos = stream.getPosition();
        writer.writeUInt8(0);

        int npackets = 0;

        uint8 const* it = pixels + static_cast<ptrdiff_t>(y) * width;
        for (int x = 0; x < width;)
        {
            int remain = (width - x);
            uint8 const* maxSameStart = nullptr;

            int samePixels = countConsecutiveValues(it, it + remain);
            [[maybe_unused]] int maxSamePixels = countMaxConsecutiveValues(it, it + remain, &maxSameStart);

            if (samePixels > maxBrunPacketSize)
            {
                samePixels = maxBrunPacketSize;
            }

            if (samePixels >= minCompressionRunLength)
            {
                ++npackets;
                writer.writeUInt8(static_cast<uint8>(samePixels));
                writer.writeUInt8(*it);

                it += samePixels;
                x += samePixels;
            }
            else
            {
                if (remain > maxBrunCopySize)
                {
                    remain = maxBrunCopySize;
                }

                if (maxSamePixels >= minCompressionRunLength && remain > (maxSameStart - it))
                {
                    remain = static_cast<int>(maxSameStart - it);
                }

                ++npackets;
                writer.writeInt8(static_cast<int8>(-remain));
                for (int i = 0; i < remain; ++i, ++it)
                {
                    writer.writeUInt8(*it);
                }

                x += remain;
            }
        }

        int64 const restorePos = stream.getPosition();
        stream.seek(npacketsPos, StreamSeekOrigin::Begin);
        writer.writeUInt8(npackets < maxPacketCount ? static_cast<uint8>(npackets) : maxPacketCount);
        stream.seek(restorePos, StreamSeekOrigin::Begin);
    }

    void FlicImageEncoder::writeLcChunk(Stream& stream, uint8 const* pixels)
    {
        BinaryWriter writer = BinaryWriter::littleEndian(stream);

        int skipLines = 0;
        for (int y = 0; y < height; ++y)
        {
            uint8 const* prevIt = prevFrameData.asPointer() + static_cast<ptrdiff_t>(y) * width;
            uint8 const* it = pixels + static_cast<ptrdiff_t>(y) * width;

            bool different = false;
            for (int x = 0; x < width; ++x, ++it, ++prevIt)
            {
                if (*prevIt != *it)
                {
                    different = true;
                    break;
                }
            }

            if (different)
            {
                break;
            }

            ++skipLines;
        }

        int skipEndLines = 0;
        for (int y = height - 1; y > skipLines; --y)
        {
            uint8 const* prevIt = prevFrameData.asPointer() + static_cast<ptrdiff_t>(y) * width;
            uint8 const* it = pixels + static_cast<ptrdiff_t>(y) * width;

            bool different = false;
            for (int x = 0; x < width; ++x, ++it, ++prevIt)
            {
                if (*prevIt != *it)
                {
                    different = true;
                    break;
                }
            }

            if (different)
            {
                break;
            }

            ++skipEndLines;
        }

        int const nlines = (height - skipEndLines - skipLines);

        int64 const chunkBeginPos = stream.getPosition();
        writer.writeUInt32(0);
        writer.writeUInt16(fliLcChunk);
        writer.writeUInt16(static_cast<uint16>(skipLines));
        writer.writeUInt16(static_cast<uint16>(nlines));

        for (int y = skipLines; y < skipLines + nlines; ++y)
        {
            writeLcLineChunk(stream, pixels, y);
        }

        if (nlines > 0)
        {
            std::memcpy(
                prevFrameData.asMutablePointer() + static_cast<usize>(skipLines) * static_cast<usize>(width),
                pixels + static_cast<ptrdiff_t>(skipLines) * width,
                static_cast<usize>(nlines) * static_cast<usize>(width));
        }

        int64 chunkEndPos = stream.getPosition();
        if ((chunkEndPos != 0) && ((chunkEndPos - chunkBeginPos) & 1))
        {
            ++chunkEndPos;
        }

        stream.seek(chunkBeginPos, StreamSeekOrigin::Begin);
        writer.writeUInt32(static_cast<uint32>(chunkEndPos - chunkBeginPos));
        stream.seek(chunkEndPos, StreamSeekOrigin::Begin);
    }

    void FlicImageEncoder::writeLcLineChunk(Stream& stream, uint8 const* pixels, int y)
    {
        BinaryWriter writer = BinaryWriter::littleEndian(stream);

        int64 const npacketsPos = stream.getPosition();
        writer.writeUInt8(0);

        int npackets = 0;
        int skipPixels = 0;

        uint8 const* prevIt = prevFrameData.asPointer() + static_cast<ptrdiff_t>(y) * width;
        uint8 const* it = pixels + static_cast<ptrdiff_t>(y) * width;

        for (int x = 0; x < width;)
        {
            if (*prevIt != *it)
            {
                while (skipPixels > 255)
                {
                    ++npackets;
                    writer.writeUInt8(255);
                    writer.writeUInt8(0);

                    skipPixels -= 255;
                }

                ++npackets;
                writer.writeUInt8(static_cast<uint8>(skipPixels));

                int remain = (width - x);
                if (remain > maxLcCopySize)
                {
                    remain = maxLcCopySize;
                }

                uint8 const* maxUnchangedStart = nullptr;
                int const maxUnchangedPixels = countMaxConsecutiveEqualValues(prevIt, prevIt + remain, it, it + remain, &maxUnchangedStart);
                if (maxUnchangedPixels > minCompressionRunLength && remain > (maxUnchangedStart - it))
                {
                    remain = static_cast<int>(maxUnchangedStart - it);
                }

                uint8 const* maxSameStart = nullptr;
                int samePixels = countConsecutiveValues(it, it + remain);
                [[maybe_unused]] int const maxSamePixels = countMaxConsecutiveValues(it, it + remain, &maxSameStart);

                if (samePixels > maxLcCopySize)
                {
                    samePixels = maxLcCopySize;
                }

                if (samePixels >= minCompressionRunLength)
                {
                    writer.writeInt8(static_cast<int8>(-samePixels));
                    writer.writeUInt8(*it);

                    prevIt += samePixels;
                    it += samePixels;
                    x += samePixels;
                }
                else
                {
                    if (remain > maxLcPacketSize)
                    {
                        remain = maxLcPacketSize;
                    }

                    if (maxSamePixels >= minCompressionRunLength && remain > (maxSameStart - it))
                    {
                        remain = static_cast<int>(maxSameStart - it);
                    }

                    writer.writeUInt8(static_cast<uint8>(remain));
                    for (int i = 0; i < remain; ++i, ++it)
                    {
                        writer.writeUInt8(*it);
                    }

                    prevIt += remain;
                    x += remain;
                }

                skipPixels = 0;
            }
            else
            {
                ++skipPixels;
                ++prevIt;
                ++it;
                ++x;
            }
        }

        if (skipPixels != width)
        {
            int64 const restorePos = stream.getPosition();
            stream.seek(npacketsPos, StreamSeekOrigin::Begin);
            writer.writeUInt8(npackets < maxPacketCount ? static_cast<uint8>(npackets) : maxPacketCount);
            stream.seek(restorePos, StreamSeekOrigin::Begin);
        }
    }

    ErrorResult<Data::EncoderError> FlicImageEncoder::encode()
    {
        auto const& context = getEncodingContext();
        Stream* const outputStream = context.stream;

        if (context.decoder == nullptr || outputStream == nullptr || !outputStream->canWrite())
        {
            return Data::EncoderError::InvalidInput;
        }

        auto decoder = dynamic_cast<ImageDecoder const*>(context.decoder);
        if (decoder == nullptr)
        {
            return Data::EncoderError::NotSupported;
        }

        auto* image = decoder->getImage();
        if (image == nullptr || image->frames.isEmpty())
        {
            return Data::EncoderError::InvalidInput;
        }

        frameCount = decoder->getFrameCount();
        if (frameCount <= 0)
        {
            return Data::EncoderError::InvalidInput;
        }

        auto firstFrameResult = decoder->getFrameBuffer(0);
        if (firstFrameResult.isError())
        {
            return Data::EncoderError::InvalidInput;
        }

        auto const firstFrame = firstFrameResult.getValue();
        width = firstFrame.width;
        height = firstFrame.height;

        if (width <= 0 || height <= 0)
        {
            return Data::EncoderError::InvalidInput;
        }

        if (firstFrame.format != Data::PixelFormat::Indexed8)
        {
            return Data::EncoderError::NotSupported;
        }

        BinaryWriter writer = BinaryWriter::littleEndian(*outputStream);

        int64 const fileStartPos = outputStream->getPosition();

        Header header;
        std::memset(&header, 0, sizeof(Header));
        header.magic = flcMagicNumber;
        header.frames = static_cast<uint16>(frameCount);
        header.width = static_cast<uint16>(width);
        header.height = static_cast<uint16>(height);
        header.depth = 8;
        header.flags = 0;
        header.speed = image->frames.getCount() > 0 && image->frames[0].durationMs.hasValue() 
            ? static_cast<uint32>(image->frames[0].durationMs.getValue()) 
            : defaultFliSpeed;

        writer.writeUInt32(header.fileSize);
        writer.writeUInt16(header.magic);
        writer.writeUInt16(header.frames);
        writer.writeUInt16(header.width);
        writer.writeUInt16(header.height);
        writer.writeUInt16(header.depth);
        writer.writeUInt16(header.flags);
        writer.writeUInt32(header.speed);
        
        for (int i = 0; i < headerPadding1Size; ++i)
        {
            writer.writeUInt8(0);
        }
        
        writer.writeUInt32(header.oframe1);
        writer.writeUInt32(header.oframe2);
        
        for (int i = 0; i < headerPadding2Size; ++i)
        {
            writer.writeUInt8(0);
        }

        prevFrameData.resize(static_cast<usize>(width) * static_cast<usize>(height));

        for (int i = 0; i < frameCount; ++i)
        {
            auto frameResult = decoder->getFrameBuffer(i);
            if (frameResult.isError())
            {
                return Data::EncoderError::InvalidInput;
            }

            auto const frame = frameResult.getValue();

            if (i == 0)
            {
                offsetFrame1 = static_cast<int>(outputStream->getPosition());
            }
            else if (i == 1)
            {
                offsetFrame2 = static_cast<int>(outputStream->getPosition());
            }

            int64 const frameStartPos = outputStream->getPosition();
            int nchunks = 0;

            writer.writeUInt32(0);
            writer.writeUInt16(0);
            writer.writeUInt16(0);
            writer.writeUInt32(0);
            writer.writeUInt32(0);

            Colormap colormap;
            if (image->frames[i].image.palette.hasValue())
            {
                auto const& palette = image->frames[i].image.palette.getValue();
                usize const stride = palette.getStride();
                usize const count = std::min(static_cast<usize>(colormapSize), palette.colorCount);
                
                for (usize j = 0; j < count; ++j)
                {
                    colormap[static_cast<int>(j)].r = palette.data[j * stride + 0];
                    colormap[static_cast<int>(j)].g = palette.data[j * stride + 1];
                    colormap[static_cast<int>(j)].b = palette.data[j * stride + 2];
                }
            }

            if (i == 0 || prevColormap != colormap)
            {
                writeColorChunk(*outputStream, colormap);
                ++nchunks;
            }

            if (i == 0)
            {
                writeBrunChunk(*outputStream, frame.data);
                ++nchunks;

                std::memcpy(prevFrameData.asMutablePointer(), frame.data, static_cast<usize>(width) * static_cast<usize>(height));
            }
            else
            {
                writeLcChunk(*outputStream, frame.data);
                ++nchunks;
            }

            int64 const frameEndPos = outputStream->getPosition();
            outputStream->seek(frameStartPos, StreamSeekOrigin::Begin);
            writer.writeUInt32(static_cast<uint32>(frameEndPos - frameStartPos));
            writer.writeUInt16(fliFrameMagicNumber);
            writer.writeUInt16(static_cast<uint16>(nchunks));
            outputStream->seek(frameEndPos, StreamSeekOrigin::Begin);
        }

        int64 const fileEndPos = outputStream->getPosition();
        outputStream->seek(fileStartPos, StreamSeekOrigin::Begin);

        header.fileSize = static_cast<uint32>(fileEndPos - fileStartPos);
        header.oframe1 = static_cast<uint32>(offsetFrame1);
        header.oframe2 = static_cast<uint32>(offsetFrame2);

        writer.writeUInt32(header.fileSize);
        writer.writeUInt16(header.magic);
        writer.writeUInt16(header.frames);

        outputStream->seek(fileStartPos + frameOffsetsPosition, StreamSeekOrigin::Begin);
        writer.writeUInt32(header.oframe1);
        writer.writeUInt32(header.oframe2);

        outputStream->seek(fileEndPos, StreamSeekOrigin::Begin);

        return makeSuccess<Data::EncoderError>();
    }
}
