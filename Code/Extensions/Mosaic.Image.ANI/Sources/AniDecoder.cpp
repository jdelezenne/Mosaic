#include "AniDecoder.hpp"
#include "AniFormat.hpp"
#include "BmpDib.hpp"
#include "IcoImageDecoder.hpp"
#include "Riff.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Ark/Collections/ByteOrder.hpp"
#include "Mosaic/Storage/MemoryStream.hpp"
#include "Mosaic/Storage/Stream.hpp"

namespace Mosaic
{
    using namespace Mosaic::Riff;

    ErrorResult<Data::DecoderError> AniDecoder::decode()
    {
        if (image != nullptr)
        {
            return makeSuccess<Data::DecoderError>();
        }

        auto& source = getSource();
        if (!source.stream || !source.stream->canRead())
        {
            return Data::DecoderError::InvalidData;
        }

        RiffRoot rr;
        if (!readRiffRoot(*source.stream, rr) || rr.chunk.type != makeFourCC('A', 'C', 'O', 'N'))
        {
            return Data::DecoderError::UnsupportedFormat;
        }

        Vector<Data::ImageBuffer> images;
        Vector<Vector<uint8>> pixelBuffers;
        Vector<std::pair<int, int>> hotspots;
        Vector<int> rates; // jiffies per frame
        Vector<int> image;
        int loopCount = 0;
        uint32 nFrames = 0;
        uint32 nSteps = 0;
        uint32 flags = 0;
        uint32 defaultJifRate = 0;

        enumerateChildren(
            *source.stream,
            rr.chunk,
            [&](Chunk const& c)
            {
                if (c.id == makeFourCC('a', 'n', 'i', 'h'))
                {
                    Vector<uint8> data;

                    if (readChunkData(*source.stream, c, data) >= sizeof(Ani::AniHeader))
                    {
                        Ani::AniHeader hdr{};
                        std::memcpy(&hdr, data.asPointer(), sizeof(hdr));
                        nFrames = hdr.cFrames;
                        nSteps = hdr.cSteps;
                        flags = hdr.flags;
                        defaultJifRate = hdr.jifRate;
                        Ark::Collections::Slice<uint8 const> const chunkBytes(data.asPointer(), data.getCount());
                        loopCount = static_cast<int>(Ark::ByteSwap::loadUInt32LE(chunkBytes.subslice(Ani::aniHeaderLoopCountOffset)));
                    }
                }
                return true;
            });

        enumerateChildren(
            *source.stream,
            rr.chunk,
            [&](Chunk const& c)
            {
                if (c.id == makeFourCC('r', 'a', 't', 'e'))
                {
                    Vector<uint8> data;

                    if (readChunkData(*source.stream, c, data) >= sizeof(uint32))
                    {
                        Ark::Collections::Slice<uint8 const> const chunkBytes(data.asPointer(), data.getCount());
                        usize count = data.getCount() / sizeof(uint32);
                        rates.reserve(count);
                        for (usize i = 0; i < count; ++i)
                        {
                            rates.append(static_cast<int>(Ark::ByteSwap::loadUInt32LE(chunkBytes.subslice(i * sizeof(uint32)))));
                        }
                    }
                }
                else if (c.id == makeFourCC('s', 'e', 'q', ' '))
                {
                    Vector<uint8> data;

                    if (readChunkData(*source.stream, c, data) >= sizeof(uint32))
                    {
                        Ark::Collections::Slice<uint8 const> const chunkBytes(data.asPointer(), data.getCount());
                        usize count = data.getCount() / sizeof(uint32);
                        image.reserve(count);
                        for (usize i = 0; i < count; ++i)
                        {
                            image.append(static_cast<int>(Ark::ByteSwap::loadUInt32LE(chunkBytes.subslice(i * sizeof(uint32)))));
                        }
                    }
                }
                else if (c.id == makeFourCC('L', 'I', 'S', 'T') && c.hasType && c.type == makeFourCC('f', 'r', 'a', 'm'))
                {
                    bool preferIcon = (flags & Ani::flagIcon) != 0u;
                    enumerateChildren(
                        *source.stream,
                        c,
                        [&](Chunk const& fc)
                        {
                            Vector<uint8> bytes;

                            if (readChunkData(*source.stream, fc, bytes) == 0)
                            {
                                return true;
                            }
                            bool decoded = false;

                            if (preferIcon)
                            {
                                Data::DataSource sub;
                                sub.stream = std::make_shared<MemoryStream>(Vector<uint8>(bytes.begin(), bytes.end()));
                                IcoImageDecoder ico;
                                auto initRes = ico.initialize(sub);
                                if (!initRes.isError())
                                {
                                    auto decodeRes = ico.decode();
                                    if (!decodeRes.isError())
                                    {
                                        auto* seq = ico.getImage();
                                        if (seq)
                                        {
                                            int frameCount = ico.getFrameCount();
                                            for (int i = 0; i < frameCount; ++i)
                                            {
                                                auto fbResult = ico.getFrameBuffer(i);
                                                if (!fbResult.isError())
                                                {
                                                    auto const& fb = fbResult.getValue();
                                                    
                                                    Data::ImageBuffer imageBuffer;
                                                    imageBuffer.width = fb.width;
                                                    imageBuffer.height = fb.height;
                                                    imageBuffer.stride = fb.stride;
                                                    imageBuffer.format = fb.format;
                                                    imageBuffer.channels = (fb.format == Data::PixelFormat::RGBA8) ? 4 : 3;
                                                    imageBuffer.bitDepth = 8;
                                                    
                                                    Vector<uint8> pixelData;
                                                    usize dataSize = static_cast<usize>(fb.height) * static_cast<usize>(fb.stride);
                                                    pixelData.resize(dataSize);
                                                    std::memcpy(pixelData.asMutablePointer(), fb.data, dataSize);
                                                    
                                                    images.append(std::move(imageBuffer));
                                                    pixelBuffers.append(std::move(pixelData));
                                                    
                                                    if (seq->frames[static_cast<usize>(i)].hotspot.hasValue())
                                                    {
                                                        hotspots.appendMake(seq->frames[static_cast<usize>(i)].hotspot->x, seq->frames[static_cast<usize>(i)].hotspot->y);
                                                    }
                                                    else
                                                    {
                                                        hotspots.appendMake(0, 0);
                                                    }
                                                }
                                            }
                                            decoded = !images.isEmpty();
                                        }
                                    }
                                }
                            }

                            if (!decoded)
                            {
                                Bmp::BmpDibResult dib = Bmp::decodeBmpDib(bytes.asPointer(), bytes.getCount());
                                if (dib.success)
                                {
                                    Data::ImageBuffer imageBuffer = std::move(dib.image);
                                    if (imageBuffer.format == Data::PixelFormat::BGRA8)
                                    {
                                        for (int y = 0; y < imageBuffer.height; ++y)
                                        {
                                            uint8* row = dib.pixels.asMutablePointer() + static_cast<usize>(y) * static_cast<usize>(imageBuffer.width) * 4u;
                                            for (int x = 0; x < imageBuffer.width; ++x)
                                            {
                                                std::swap(row[static_cast<usize>(x) * 4u + 0], row[static_cast<usize>(x) * 4u + 2]);
                                            }
                                        }
                                        imageBuffer.format = Data::PixelFormat::RGBA8;
                                    }

                                    images.append(std::move(imageBuffer));
                                    pixelBuffers.append(std::move(dib.pixels));
                                    hotspots.appendMake(std::make_pair(0, 0));
                                }
                            }

                            return true;
                        });
                }

                return true;
            });

        if (images.isEmpty())
        {
            return Data::DecoderError::InvalidData;
        }

        auto* out = new Data::Image();
        if (loopCount != 0)
        {
            out->loopCount = Ark::Option<int>{loopCount};
        }

        auto addFrameByIndex = [&](int idx)
        {
            if (idx >= 0 && static_cast<usize>(idx) < images.getCount())
            {
                Data::ImageFrame imageFrame;
                imageFrame.image = std::move(images[static_cast<usize>(idx)]);

                int hx = (static_cast<usize>(idx) < hotspots.getCount()) ? hotspots[static_cast<usize>(idx)].first : 0;
                int hy = (static_cast<usize>(idx) < hotspots.getCount()) ? hotspots[static_cast<usize>(idx)].second : 0;

                if (hx != 0 || hy != 0)
                {
                    Data::Hotspot hs;
                    hs.x = hx;
                    hs.y = hy;
                    imageFrame.hotspot = Ark::Option<Data::Hotspot>{hs};
                }

                int jiffies = 0;
                if (!rates.isEmpty())
                {
                    jiffies = rates[static_cast<usize>(idx % rates.getCount())];
                }
                else if (defaultJifRate > 0)
                {
                    jiffies = static_cast<int>(defaultJifRate);
                }
                
                if (jiffies > 0)
                {
                    int ms = jiffies * 1000 / 60;
                    imageFrame.durationMs = Ark::Option<int>{ms};
                }
                else
                {
                    imageFrame.durationMs = Ark::Option<int>{100};
                }

                out->frames.append(std::move(imageFrame));
            }
        };

        if (!image.isEmpty())
        {
            for (int id : image)
            {
                addFrameByIndex(id);
            }
        }
        else
        {
            for (usize i = 0; i < images.getCount(); ++i)
            {
                addFrameByIndex(static_cast<int>(i));
            }
        }

        this->image.reset(out);
        imagePixelBuffers = pixelBuffers;

        return makeSuccess<Data::DecoderError>();
    }

    Data::Image const* AniDecoder::getImage() const
    {
        return image.get();
    }

    int AniDecoder::getFrameCount() const
    {
        return image ? static_cast<int>(image->frames.getCount()) : 0;
    }

    Result<Data::FrameBuffer, Data::DecoderError> AniDecoder::getFrameBuffer(int frameIndex) const
    {
        if (image == nullptr || frameIndex < 0 || static_cast<usize>(frameIndex) >= imagePixelBuffers.getCount())
        {
            return Data::DecoderError::InvalidData;
        }
        auto const& img = image->frames[static_cast<usize>(frameIndex)].image;
        Data::FrameBuffer fb;
        fb.width = img.width;
        fb.height = img.height;
        fb.stride = img.stride;
        fb.format = img.format;
        fb.data = imagePixelBuffers[static_cast<usize>(frameIndex)].asPointer();
        return Result<Data::FrameBuffer, Data::DecoderError>(fb);
    }
}
