#include "StbImageDecoder.hpp"

#include <stb_image.h>

namespace Mosaic
{
    ErrorResult<Data::DecoderError> StbImageDecoder::decode()
    {
        auto& source = getSource();

        int64 const length = source.stream->getLength();
        if (length <= 0)
        {
            return Data::DecoderError::InvalidData;
        }

        Vector<uint8> buffer;
        buffer.resize(static_cast<usize>(length));

        usize const bytesRead = source.stream->read(buffer.asMutablePointer(), buffer.getCount());
        if (bytesRead != buffer.getCount())
        {
            return Data::DecoderError::IoError;
        }

        int width = 0, height = 0, channels = 0;
        stbi_uc* data = stbi_load_from_memory(buffer.asPointer(), static_cast<int>(buffer.getCount()), &width, &height, &channels, 0);
        if (data == nullptr)
        {
            return Data::DecoderError::InvalidData;
        }

        image = Mosaic::makeUnique<Data::Image>();

        Data::ImageFrame frame;
        frame.image.width = width;
        frame.image.height = height;
        frame.image.channels = channels;
        frame.image.bitDepth = 8;

        switch (channels)
        {
            case 1:
                frame.image.format = Data::PixelFormat::Gray8;
                break;
            case 2:
                frame.image.format = Data::PixelFormat::GrayAlpha8;
                break;
            case 3:
                frame.image.format = Data::PixelFormat::RGB8;
                break;
            case 4:
                frame.image.format = Data::PixelFormat::RGBA8;
                break;
            default:
                frame.image.format = Data::PixelFormat::Unknown;
                break;
        }

        frame.image.stride = width * channels;
        image->frames.append(std::move(frame));

        imageBuffer.resize(static_cast<usize>(width) * static_cast<usize>(height) * static_cast<usize>(channels));
        std::memcpy(imageBuffer.asMutablePointer(), data, imageBuffer.getCount());

        stbi_image_free(data);

        return makeSuccess<Data::DecoderError>();
    }

    Result<Data::FrameBuffer, Data::DecoderError> StbImageDecoder::getFrameBuffer(int frameIndex) const
    {
        if (image == nullptr || frameIndex != 0)
        {
            return Data::DecoderError::InvalidData;
        }

        auto const& frame = image->frames.front().image;

        Data::FrameBuffer frameBuffer{
            .width = frame.width,
            .height = frame.height,
            .stride = frame.stride,
            .format = frame.format,
            .data = imageBuffer.asPointer(),
        };
        return frameBuffer;
    }
}
