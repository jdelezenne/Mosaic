#include "LibwebpImageDecoder.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"

#include <cstring>

#include <webp/decode.h>
#include <webp/demux.h>

namespace Mosaic::libwebp
{
    ErrorResult<Data::DecoderError> libwebpImageDecoder::decode()
    {
        if (image != nullptr)
        {
            return makeSuccess<Data::DecoderError>();
        }

        auto& source = getSource();
        if (source.stream == nullptr || !source.stream->canRead())
        {
            return Data::DecoderError::InvalidData;
        }

        Vector<uint8> data;
        if (!Stream::readAll(*source.stream, data))
        {
            return Data::DecoderError::InvalidData;
        }

        WebPData webpData;
        webpData.bytes = data.asPointer();
        webpData.size = data.getCount();

        WebPDemuxer* demux = WebPDemux(&webpData);
        if (demux == nullptr)
        {
            return Data::DecoderError::InvalidData;
        }

        int const width = static_cast<int>(WebPDemuxGetI(demux, WEBP_FF_CANVAS_WIDTH));
        int const height = static_cast<int>(WebPDemuxGetI(demux, WEBP_FF_CANVAS_HEIGHT));
        int const frameCount = static_cast<int>(WebPDemuxGetI(demux, WEBP_FF_FRAME_COUNT));

        if (width <= 0 || height <= 0 || frameCount <= 0)
        {
            WebPDemuxDelete(demux);
            return Data::DecoderError::InvalidData;
        }

        image = Mosaic::makeUnique<Data::Image>();
        frameBuffers.resize(static_cast<usize>(frameCount));

        WebPIterator iter;
        if (WebPDemuxGetFrame(demux, 1, &iter) == 0)
        {
            WebPDemuxDelete(demux);
            return Data::DecoderError::InvalidData;
        }

        int frameIndex = 0;
        do
        {
            WebPBitstreamFeatures features;
            if (WebPGetFeatures(iter.fragment.bytes, iter.fragment.size, &features) != VP8_STATUS_OK)
            {
                continue;
            }

            int const frameWidth = iter.width;
            int const frameHeight = iter.height;
            int const frameX = iter.x_offset;
            int const frameY = iter.y_offset;
            int const duration = iter.duration;

            usize const pixelCount = static_cast<usize>(width) * static_cast<usize>(height);
            frameBuffers[static_cast<usize>(frameIndex)].resize(pixelCount * 4);
            uint8* pixels = frameBuffers[static_cast<usize>(frameIndex)].asMutablePointer();

            if (frameIndex == 0)
            {
                std::memset(pixels, 0, pixelCount * 4);
            }
            else
            {
                std::memcpy(pixels, frameBuffers[static_cast<usize>(frameIndex - 1)].asPointer(), pixelCount * 4);
            }

            uint8* framePixels = WebPDecodeRGBA(iter.fragment.bytes, iter.fragment.size, nullptr, nullptr);
            if (framePixels == nullptr)
            {
                continue;
            }

            for (int y = 0; y < frameHeight; ++y)
            {
                int const targetY = frameY + y;
                if (targetY < 0 || targetY >= height)
                {
                    continue;
                }

                for (int x = 0; x < frameWidth; ++x)
                {
                    int const targetX = frameX + x;
                    if (targetX < 0 || targetX >= width)
                    {
                        continue;
                    }

                    int const sourceIndex = (y * frameWidth + x) * 4;
                    int const targetIndex = (targetY * width + targetX) * 4;

                    uint8 const alpha = framePixels[sourceIndex + 3];
                    if (alpha > 0)
                    {
                        pixels[targetIndex + 0] = framePixels[sourceIndex + 0];
                        pixels[targetIndex + 1] = framePixels[sourceIndex + 1];
                        pixels[targetIndex + 2] = framePixels[sourceIndex + 2];
                        pixels[targetIndex + 3] = alpha;
                    }
                }
            }

            WebPFree(framePixels);

            Data::ImageFrame imageFrame;
            imageFrame.image.width = width;
            imageFrame.image.height = height;
            imageFrame.image.channels = 4;
            imageFrame.image.bitDepth = 8;
            imageFrame.image.format = Data::PixelFormat::RGBA8;
            imageFrame.image.stride = width * 4;
            imageFrame.image.colorSpace = Data::ColorSpace::sRGB;
            imageFrame.durationMs = duration;

            image->frames.append(imageFrame);
            ++frameIndex;
        }
        while (WebPDemuxNextFrame(&iter));

        WebPDemuxReleaseIterator(&iter);
        WebPDemuxDelete(demux);

        return makeSuccess<Data::DecoderError>();
    }

    Result<Data::FrameBuffer, Data::DecoderError> libwebpImageDecoder::getFrameBuffer(int frameIndex) const
    {
        if (frameIndex < 0 || frameIndex >= static_cast<int>(frameBuffers.getCount()))
        {
            return Data::DecoderError::InvalidData;
        }

        if (image == nullptr || frameBuffers.isEmpty())
        {
            return Data::DecoderError::InvalidData;
        }

        Data::FrameBuffer frameBuffer;
        frameBuffer.data = frameBuffers[static_cast<usize>(frameIndex)].asPointer();
        frameBuffer.width = image->frames[static_cast<usize>(frameIndex)].image.width;
        frameBuffer.height = image->frames[static_cast<usize>(frameIndex)].image.height;
        frameBuffer.stride = image->frames[static_cast<usize>(frameIndex)].image.stride;
        frameBuffer.format = image->frames[static_cast<usize>(frameIndex)].image.format;

        return frameBuffer;
    }
}
