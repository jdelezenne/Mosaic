#include "StbImageEncoder.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/Data/ImageDecoder.hpp"
#include "Mosaic/Graphics/ImageConversions.hpp"
#include "Mosaic/Storage/Stream.hpp"

#include <stb_image_write.h>

namespace Mosaic
{
    ErrorResult<Data::EncoderError> StbImageEncoder::encode()
    {
        auto const& context = getEncodingContext();
        Stream* const outputStream = context.stream;

        if (context.decoder == nullptr)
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

        int selectedFrame = Data::getEncodingOption<int>(context.options, "image.frameIndex", 0);
        if (selectedFrame < 0 || selectedFrame >= decoder->getFrameCount())
        {
            return Data::EncoderError::InvalidOption;
        }

        auto bufferResult = decoder->getFrameBuffer(selectedFrame);
        if (bufferResult.isError())
        {
            return Data::EncoderError::InvalidInput;
        }

        auto const buffer = bufferResult.getValue();
        Data::ImageBuffer imageBuffer;
        imageBuffer.width = buffer.width;
        imageBuffer.height = buffer.height;
        imageBuffer.stride = buffer.stride;
        imageBuffer.format = buffer.format;

        int channelCount = 0;
        uint8 const* sourcePixels = buffer.data;
        int const sourceStride = imageBuffer.stride > 0 ? imageBuffer.stride : imageBuffer.width * static_cast<int>(imageBuffer.getBytesPerPixel());

        Vector<uint8> converted;
        switch (imageBuffer.format)
        {
            case Data::PixelFormat::Indexed8:
                if (!image->frames[selectedFrame].image.palette.hasValue() || image->frames[selectedFrame].image.palette.getValue().isEmpty())
                {
                    return Data::EncoderError::InvalidInput;
                }

                channelCount = 4;
                converted = Graphics::ImageConversions::convertPixelFormat(
                    sourcePixels,
                    sourceStride,
                    image->frames[selectedFrame].image.palette.getValue().asPointer(),
                    imageBuffer.width,
                    imageBuffer.height,
                    Data::PixelFormat::Indexed8,
                    Data::PixelFormat::RGBA8);
                sourcePixels = converted.asPointer();
                break;

            case Data::PixelFormat::Gray8:
                channelCount = 1;
                break;

            case Data::PixelFormat::GrayAlpha8:
                channelCount = 2;
                break;

            case Data::PixelFormat::RGB8:
                channelCount = 3;
                break;

            case Data::PixelFormat::RGBA8:
                channelCount = 4;
                break;

            case Data::PixelFormat::BGR8:
            {
                channelCount = 3;
                converted = Graphics::ImageConversions::convertPixelFormat(
                    sourcePixels,
                    sourceStride,
                    imageBuffer.width,
                    imageBuffer.height,
                    Data::PixelFormat::BGR8,
                    Data::PixelFormat::RGB8);
                sourcePixels = converted.asPointer();
                break;
            }

            case Data::PixelFormat::BGRA8:
            {
                channelCount = 4;
                converted = Graphics::ImageConversions::convertPixelFormat(
                    sourcePixels,
                    sourceStride,
                    imageBuffer.width,
                    imageBuffer.height,
                    Data::PixelFormat::BGRA8,
                    Data::PixelFormat::RGBA8);
                sourcePixels = converted.asPointer();
                break;
            }

            default:
                return Data::EncoderError::NotSupported;
        }

        Data::FileExtension const fileExtension = context.extension;

        auto writeCallback = [](void* context, void* data, int size)
        {
            Stream* stream = static_cast<Stream*>(context);
            if (stream->canWrite())
            {
                stream->write(data, static_cast<usize>(size));
            }
        };
        stbi_write_func* writeFunc = writeCallback;

        int const rowStride = (converted.getCount() != 0 && sourcePixels == converted.asPointer())
                                ? imageBuffer.width * channelCount
                                : (imageBuffer.stride > 0 ? imageBuffer.stride : imageBuffer.width * channelCount);

        if (fileExtension == "png")
        {
            int result = stbi_write_png_to_func(
                writeFunc,
                outputStream,
                imageBuffer.width,
                imageBuffer.height,
                channelCount,
                sourcePixels,
                rowStride);
            return result != 0 ? ErrorResult<Data::EncoderError>{} : Data::EncoderError::IoError;
        }

        uint8 const* dataPtr = sourcePixels;
        Vector<uint8> packed;

        if (rowStride != imageBuffer.width * channelCount)
        {
            packed.resize(static_cast<size_t>(imageBuffer.width) * static_cast<size_t>(imageBuffer.height) * static_cast<size_t>(channelCount));

            for (int y = 0; y < imageBuffer.height; ++y)
            {
                uint8 const* srcRow = sourcePixels + static_cast<size_t>(y) * static_cast<size_t>(rowStride);
                uint8* dstRow = packed.asMutablePointer() + static_cast<size_t>(y) * static_cast<size_t>(imageBuffer.width) * static_cast<size_t>(channelCount);
                std::memcpy(dstRow, srcRow, static_cast<size_t>(imageBuffer.width) * static_cast<size_t>(channelCount));
            }

            dataPtr = packed.asPointer();
        }

        if (fileExtension == "jpg" || fileExtension == "jpeg")
        {
            int jpgComp = channelCount;
            Vector<uint8> jpgData;
            if (channelCount == 4)
            {
                jpgComp = 3;
                jpgData = Graphics::ImageConversions::convertPixelFormat(dataPtr, imageBuffer.width * 4, imageBuffer.width, imageBuffer.height, Data::PixelFormat::RGBA8, Data::PixelFormat::RGB8);
                dataPtr = jpgData.asPointer();
            }
            else if (channelCount == 2)
            {
                jpgComp = 1;
                jpgData = Graphics::ImageConversions::convertPixelFormat(dataPtr, imageBuffer.width * 2, imageBuffer.width, imageBuffer.height, Data::PixelFormat::GrayAlpha8, Data::PixelFormat::Gray8);
                dataPtr = jpgData.asPointer();
            }

            int const quality = 90;
            int result = stbi_write_jpg_to_func(writeFunc, outputStream, imageBuffer.width, imageBuffer.height, jpgComp, dataPtr, quality);
            return result != 0 ? ErrorResult<Data::EncoderError>{} : Data::EncoderError::IoError;
        }

        if (fileExtension == "bmp")
        {
            int bmpComp = channelCount;
            Vector<uint8> bmpData;

            if (channelCount == 2)
            {
                bmpComp = 1;
                bmpData = Graphics::ImageConversions::convertPixelFormat(dataPtr, imageBuffer.width * 2, imageBuffer.width, imageBuffer.height, Data::PixelFormat::GrayAlpha8, Data::PixelFormat::Gray8);
                dataPtr = bmpData.asPointer();
            }

            int result = stbi_write_bmp_to_func(writeFunc, outputStream, imageBuffer.width, imageBuffer.height, bmpComp, dataPtr);
            return result != 0 ? ErrorResult<Data::EncoderError>{} : Data::EncoderError::IoError;
        }

        if (fileExtension == "tga")
        {
            int tgaComp = channelCount == 2 ? 1 : channelCount;
            Vector<uint8> tgaData;

            if (channelCount == 2)
            {
                tgaData = Graphics::ImageConversions::convertPixelFormat(dataPtr, imageBuffer.width * 2, imageBuffer.width, imageBuffer.height, Data::PixelFormat::GrayAlpha8, Data::PixelFormat::Gray8);
                dataPtr = tgaData.asPointer();
            }

            int result = stbi_write_tga_to_func(writeFunc, outputStream, imageBuffer.width, imageBuffer.height, tgaComp, dataPtr);
            return result != 0 ? ErrorResult<Data::EncoderError>{} : Data::EncoderError::IoError;
        }

        if (fileExtension == "hdr")
        {
            return Data::EncoderError::NotSupported;
        }

        return Data::EncoderError::NotSupported;
    }
}