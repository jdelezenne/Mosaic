#include "GIFLIBImageDecoder.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"

#include <gif_lib.h>

namespace Mosaic::GIFLIB
{
    static int gifReadFunc(GifFileType* gif, GifByteType* buffer, int size)
    {
        auto stream = static_cast<Stream*>(gif->UserData);
        if (stream == nullptr || !stream->canRead())
        {
            return 0;
        }

        return static_cast<int>(stream->read(buffer, static_cast<usize>(size)));
    }

    ErrorResult<Data::DecoderError> GIFLIBImageDecoder::decode()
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

        int errorCode = 0;
        GifFileType* gif = DGifOpen(source.stream.get(), gifReadFunc, &errorCode);

        if (gif == nullptr)
        {
            return Data::DecoderError::InvalidData;
        }

        if (DGifSlurp(gif) == GIF_ERROR)
        {
            DGifCloseFile(gif, &errorCode);
            return Data::DecoderError::InvalidData;
        }

        int const width = gif->SWidth;
        int const height = gif->SHeight;
        int const frameCount = gif->ImageCount;

        if (width <= 0 || height <= 0 || frameCount <= 0)
        {
            DGifCloseFile(gif, &errorCode);
            return Data::DecoderError::InvalidData;
        }

        image = Mosaic::makeUnique<Data::Image>();
        frameBuffers.resize(static_cast<usize>(frameCount));
        frameDelays.resize(static_cast<usize>(frameCount));

        ColorMapObject* globalColorMap = gif->SColorMap;

        for (int i = 0; i < frameCount; ++i)
        {
            SavedImage const& savedImage = gif->SavedImages[i];
            GifImageDesc const& desc = savedImage.ImageDesc;

            ColorMapObject* colorMap = desc.ColorMap != nullptr ? desc.ColorMap : globalColorMap;

            if (colorMap == nullptr)
            {
                DGifCloseFile(gif, &errorCode);
                return Data::DecoderError::InvalidData;
            }

            int const frameWidth = desc.Width;
            int const frameHeight = desc.Height;
            int const frameLeft = desc.Left;
            int const frameTop = desc.Top;

            usize const pixelCount = static_cast<usize>(width) * static_cast<usize>(height);
            frameBuffers[static_cast<usize>(i)].resize(pixelCount * 4);
            uint8* pixels = frameBuffers[static_cast<usize>(i)].asMutablePointer();

            int transparentColorIndex = -1;
            int delayTime = 0;
            [[maybe_unused]] int disposalMethod = 0;

            for (int j = 0; j < savedImage.ExtensionBlockCount; ++j)
            {
                ExtensionBlock const& block = savedImage.ExtensionBlocks[j];
                if (block.Function == GRAPHICS_EXT_FUNC_CODE && static_cast<usize>(block.ByteCount) >= 4)
                {
                    uint8 const flags = block.Bytes[0];
                    disposalMethod = (flags >> 2) & 0x07;
                    delayTime = block.Bytes[1] | (block.Bytes[2] << 8);
                    if ((flags & 0x01) != 0)
                    {
                        transparentColorIndex = block.Bytes[3];
                    }
                }
            }

            frameDelays[static_cast<usize>(i)] = delayTime * 10;

            if (i == 0)
            {
                std::memset(pixels, 0, pixelCount * 4);
            }
            else
            {
                std::memcpy(pixels, frameBuffers[static_cast<usize>(i - 1)].asPointer(), pixelCount * 4);
            }

            for (int y = 0; y < frameHeight; ++y)
            {
                int const targetY = frameTop + y;
                if (targetY < 0 || targetY >= height)
                {
                    continue;
                }

                for (int x = 0; x < frameWidth; ++x)
                {
                    int const targetX = frameLeft + x;
                    if (targetX < 0 || targetX >= width)
                    {
                        continue;
                    }

                    int const sourceIndex = y * frameWidth + x;
                    int const targetIndex = (targetY * width + targetX) * 4;

                    uint8 const colorIndex = savedImage.RasterBits[sourceIndex];

                    if (colorIndex == transparentColorIndex)
                    {
                        continue;
                    }

                    if (colorIndex < colorMap->ColorCount)
                    {
                        GifColorType const& color = colorMap->Colors[colorIndex];
                        pixels[targetIndex + 0] = color.Red;
                        pixels[targetIndex + 1] = color.Green;
                        pixels[targetIndex + 2] = color.Blue;
                        pixels[targetIndex + 3] = 255;
                    }
                }
            }

            Data::ImageFrame imageFrame;
            imageFrame.image.width = width;
            imageFrame.image.height = height;
            imageFrame.image.channels = 4;
            imageFrame.image.bitDepth = 8;
            imageFrame.image.format = Data::PixelFormat::RGBA8;
            imageFrame.image.stride = width * 4;
            imageFrame.image.colorSpace = Data::ColorSpace::sRGB;
            imageFrame.durationMs = frameDelays[static_cast<usize>(i)];

            image->frames.append(imageFrame);
        }

        DGifCloseFile(gif, &errorCode);

        return makeSuccess<Data::DecoderError>();
    }

    Result<Data::FrameBuffer, Data::DecoderError> GIFLIBImageDecoder::getFrameBuffer(int frameIndex) const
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
