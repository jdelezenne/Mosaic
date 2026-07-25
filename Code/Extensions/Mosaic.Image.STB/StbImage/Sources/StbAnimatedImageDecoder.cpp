#include "StbAnimatedImageDecoder.hpp"

#include <stb_image.h>

namespace Mosaic
{
    ErrorResult<Data::DecoderError> StbAnimatedImageDecoder::decode()
    {
        if (image != nullptr)
        {
            return makeSuccess<Data::DecoderError>();
        }

        auto& source = getSource();

        int64 const length = source.stream->getLength();
        if (length <= 0)
        {
            return Data::DecoderError::InvalidData;
        }

        Vector<uint8> buffer;
        buffer.resize(static_cast<usize>(length));
        usize const read = source.stream->read(buffer.asMutablePointer(), buffer.getCount());
        if (read != buffer.getCount())
        {
            return Data::DecoderError::IoError;
        }

        int x = 0, y = 0, z = 0, comp = 0;
        int* delays = nullptr;
        stbi_uc* data = stbi_load_gif_from_memory(buffer.asPointer(), static_cast<int>(buffer.getCount()), &delays, &x, &y, &z, &comp, 4);
        if (data == nullptr || z <= 0)
        {
            return Data::DecoderError::InvalidData;
        }

        image = Mosaic::makeUnique<Data::Image>();
        image->frames.reserve(static_cast<usize>(z));

        usize const frameSize = static_cast<usize>(x) * static_cast<usize>(y) * static_cast<usize>(4);
        uint8 const* dataPtr = data;

        for (int i = 0; i < z; ++i)
        {
            Data::ImageFrame frame;
            frame.image.width = x;
            frame.image.height = y;
            frame.image.channels = 4;
            frame.image.bitDepth = 8;
            frame.image.format = Data::PixelFormat::RGBA8;
            frame.image.stride = x * 4;

            auto imageBuffer = Vector<uint8>(frameSize);
            std::memcpy(imageBuffer.asMutablePointer(), dataPtr, frameSize);
            frame.durationMs = Mosaic::makeOptional<int>(delays[i]);

            dataPtr += frameSize;

            image->frames.append(std::move(frame));
            imagePixelBuffers.append(std::move(imageBuffer));
        }

        stbi_image_free(data);

        if (delays != nullptr)
        {
            stbi_image_free(delays);
        }

        return makeSuccess<Data::DecoderError>();
    }

    Result<Data::FrameBuffer, Data::DecoderError> StbAnimatedImageDecoder::getFrameBuffer(int frameIndex) const
    {
        if (image == nullptr || frameIndex < 0 || static_cast<usize>(frameIndex) >= image->frames.getCount())
        {
            return Data::DecoderError::InvalidData;
        }

        auto const& imageBuffer = image->frames[static_cast<usize>(frameIndex)].image;

        Data::FrameBuffer frameBuffer;
        frameBuffer.width = imageBuffer.width;
        frameBuffer.height = imageBuffer.height;
        frameBuffer.stride = imageBuffer.stride;
        frameBuffer.format = imageBuffer.format;
        frameBuffer.data = imagePixelBuffers[frameIndex].asPointer();

        return frameBuffer;
    }
}
