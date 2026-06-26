#include "GIFLIBImageEncoder.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Data/ImageDecoder.hpp"
#include "Mosaic/Storage/Stream.hpp"

#include <cstring>

#include <gif_lib.h>

namespace Mosaic::GIFLIB
{
    static int gifWriteFunc(GifFileType* gif, GifByteType const* buffer, int size)
    {
        auto stream = static_cast<Stream*>(gif->UserData);
        if (stream == nullptr || !stream->canWrite())
        {
            return 0;
        }

        return static_cast<int>(stream->write(buffer, static_cast<usize>(size)));
    }

    static void quantizeToGif(uint8 const* pixels, int width, int height, Vector<uint8>& indexed, ColorMapObject*& colorMap)
    {
        indexed.resize(static_cast<usize>(width) * static_cast<usize>(height));

        int const paletteSize = 256;
        colorMap = GifMakeMapObject(paletteSize, nullptr);
        
        if (colorMap == nullptr)
        {
            return;
        }

        HashMap<uint32, uint8> colorToIndex;
        int nextIndex = 0;

        for (int y = 0; y < height; ++y)
        {
            for (int x = 0; x < width; ++x)
            {
                int const pixelIndex = y * width + x;
                uint8 const r = pixels[pixelIndex * 4 + 0];
                uint8 const g = pixels[pixelIndex * 4 + 1];
                uint8 const b = pixels[pixelIndex * 4 + 2];
                
                uint32 const color = (static_cast<uint32>(r) << 16) | (static_cast<uint32>(g) << 8) | static_cast<uint32>(b);
                
                auto iter = colorToIndex.find(color);
                if (iter != colorToIndex.end())
                {
                    indexed[static_cast<usize>(pixelIndex)] = iter->second;
                }
                else if (nextIndex < paletteSize)
                {
                    uint8 const index = static_cast<uint8>(nextIndex);
                    colorToIndex[color] = index;
                    indexed[static_cast<usize>(pixelIndex)] = index;
                    
                    colorMap->Colors[nextIndex].Red = r;
                    colorMap->Colors[nextIndex].Green = g;
                    colorMap->Colors[nextIndex].Blue = b;
                    ++nextIndex;
                }
                else
                {
                    uint8 closestIndex = 0;
                    int closestDistance = INT_MAX;
                    
                    for (int i = 0; i < nextIndex; ++i)
                    {
                        int const dr = static_cast<int>(r) - colorMap->Colors[i].Red;
                        int const dg = static_cast<int>(g) - colorMap->Colors[i].Green;
                        int const db = static_cast<int>(b) - colorMap->Colors[i].Blue;
                        int const distance = dr * dr + dg * dg + db * db;
                        
                        if (distance < closestDistance)
                        {
                            closestDistance = distance;
                            closestIndex = static_cast<uint8>(i);
                        }
                    }
                    
                    indexed[static_cast<usize>(pixelIndex)] = closestIndex;
                }
            }
        }
        
        colorMap->ColorCount = nextIndex;
    }

    ErrorResult<Data::EncoderError> GIFLIBImageEncoder::encode()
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

        int const frameCount = decoder->getFrameCount();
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
        int const width = firstFrame.width;
        int const height = firstFrame.height;

        if (width <= 0 || height <= 0 || width > 65535 || height > 65535)
        {
            return Data::EncoderError::InvalidInput;
        }

        if (firstFrame.format != Data::PixelFormat::RGBA8)
        {
            return Data::EncoderError::NotSupported;
        }

        if (firstFrame.data == nullptr)
        {
            return Data::EncoderError::InvalidInput;
        }

        int errorCode = 0;
        GifFileType* gif = EGifOpen(outputStream, gifWriteFunc, &errorCode);

        if (gif == nullptr)
        {
            return Data::EncoderError::IoError;
        }

        EGifSetGifVersion(gif, true);

        ColorMapObject* globalColorMap = nullptr;
        Vector<uint8> quantizedData;

        quantizeToGif(firstFrame.data, width, height, quantizedData, globalColorMap);

        if (globalColorMap == nullptr || globalColorMap->ColorCount == 0)
        {
            if (globalColorMap != nullptr)
            {
                GifFreeMapObject(globalColorMap);
            }
            EGifCloseFile(gif, &errorCode);
            return Data::EncoderError::InvalidInput;
        }

        if (EGifPutScreenDesc(gif, width, height, 8, 0, globalColorMap) == GIF_ERROR)
        {
            GifFreeMapObject(globalColorMap);
            EGifCloseFile(gif, &errorCode);
            return Data::EncoderError::IoError;
        }

        for (int frameIndex = 0; frameIndex < frameCount; ++frameIndex)
        {
            auto frameResult = decoder->getFrameBuffer(frameIndex);
            if (frameResult.isError())
            {
                continue;
            }

            auto const currentFrame = frameResult.getValue();
            if (currentFrame.format != Data::PixelFormat::RGBA8 || currentFrame.data == nullptr)
            {
                continue;
            }

            ColorMapObject* frameColorMap = nullptr;
            Vector<uint8> frameQuantizedData;
            quantizeToGif(currentFrame.data, width, height, frameQuantizedData, frameColorMap);

            if (frameColorMap == nullptr || frameQuantizedData.isEmpty())
            {
                if (frameColorMap != nullptr)
                {
                    GifFreeMapObject(frameColorMap);
                }
                continue;
            }

            auto const& frameInfo = image->frames[static_cast<usize>(frameIndex)];

            if (frameCount > 1)
            {
                uint8 extensionData[4];
                extensionData[0] = 0x00;
                int const delayCs = frameInfo.durationMs.hasValue() ? frameInfo.durationMs.getValue() / 10 : 0;
                extensionData[1] = static_cast<uint8>(delayCs & 0xFF);
                extensionData[2] = static_cast<uint8>((delayCs >> 8) & 0xFF);
                extensionData[3] = 0x00;

                if (EGifPutExtension(gif, GRAPHICS_EXT_FUNC_CODE, 4, extensionData) == GIF_ERROR)
                {
                    GifFreeMapObject(frameColorMap);
                    GifFreeMapObject(globalColorMap);
                    EGifCloseFile(gif, &errorCode);
                    return Data::EncoderError::IoError;
                }
            }

            if (EGifPutImageDesc(gif, 0, 0, width, height, false, nullptr) == GIF_ERROR)
            {
                GifFreeMapObject(frameColorMap);
                GifFreeMapObject(globalColorMap);
                EGifCloseFile(gif, &errorCode);
                return Data::EncoderError::IoError;
            }

            for (int y = 0; y < height; ++y)
            {
                if (EGifPutLine(gif, &frameQuantizedData[static_cast<usize>(y) * static_cast<usize>(width)], width) == GIF_ERROR)
                {
                    GifFreeMapObject(frameColorMap);
                    GifFreeMapObject(globalColorMap);
                    EGifCloseFile(gif, &errorCode);
                    return Data::EncoderError::IoError;
                }
            }

            GifFreeMapObject(frameColorMap);
        }

        GifFreeMapObject(globalColorMap);

        if (EGifCloseFile(gif, &errorCode) == GIF_ERROR)
        {
            return Data::EncoderError::IoError;
        }

        return makeSuccess<Data::EncoderError>();
    }
}

