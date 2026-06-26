#include "LibwebpImageEncoder.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Data/ImageDecoder.hpp"
#include "Mosaic/Storage/Stream.hpp"

#include <webp/encode.h>
#include <webp/mux.h>

namespace Mosaic::libwebp
{
    static int writerFunction(uint8 const* data, usize dataSize, WebPPicture const* picture)
    {
        auto stream = static_cast<Stream*>(picture->custom_ptr);
        if (stream == nullptr || !stream->canWrite())
        {
            return 0;
        }

        return stream->write(data, dataSize) == dataSize ? 1 : 0;
    }

    ErrorResult<Data::EncoderError> libwebpImageEncoder::encode()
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

        if (width <= 0 || height <= 0 || width > 16383 || height > 16383)
        {
            return Data::EncoderError::InvalidInput;
        }

        if (frameCount == 1)
        {
            WebPPicture picture;
            if (WebPPictureInit(&picture) == 0)
            {
                return Data::EncoderError::InvalidInput;
            }

            picture.width = width;
            picture.height = height;
            picture.use_argb = 1;
            picture.writer = writerFunction;
            picture.custom_ptr = outputStream;

            if (firstFrame.format == Data::PixelFormat::RGBA8)
            {
                if (WebPPictureImportRGBA(&picture, firstFrame.data, firstFrame.stride) == 0)
                {
                    WebPPictureFree(&picture);
                    return Data::EncoderError::InvalidInput;
                }
            }
            else
            {
                WebPPictureFree(&picture);
                return Data::EncoderError::NotSupported;
            }

            WebPConfig config;
            if (WebPConfigInit(&config) == 0)
            {
                WebPPictureFree(&picture);
                return Data::EncoderError::InvalidInput;
            }

            config.quality = 90.0f;
            config.lossless = 0;

            if (WebPEncode(&config, &picture) == 0)
            {
                WebPPictureFree(&picture);
                return Data::EncoderError::IoError;
            }

            WebPPictureFree(&picture);
        }
        else
        {
            WebPAnimEncoderOptions animOptions;
            if (WebPAnimEncoderOptionsInit(&animOptions) == 0)
            {
                return Data::EncoderError::InvalidInput;
            }

            WebPAnimEncoder* encoder = WebPAnimEncoderNew(width, height, &animOptions);
            if (encoder == nullptr)
            {
                return Data::EncoderError::InvalidInput;
            }

            int timestamp = 0;

            for (int frameIndex = 0; frameIndex < frameCount; ++frameIndex)
            {
                auto frameResult = decoder->getFrameBuffer(frameIndex);
                if (frameResult.isError())
                {
                    continue;
                }

                auto const& frame = frameResult.getValue();
                auto const& frameInfo = image->frames[static_cast<usize>(frameIndex)];

                WebPPicture picture;
                if (WebPPictureInit(&picture) == 0)
                {
                    WebPAnimEncoderDelete(encoder);
                    return Data::EncoderError::InvalidInput;
                }

                picture.width = width;
                picture.height = height;
                picture.use_argb = 1;

                if (frame.format == Data::PixelFormat::RGBA8)
                {
                    if (WebPPictureImportRGBA(&picture, frame.data, frame.stride) == 0)
                    {
                        WebPPictureFree(&picture);
                        WebPAnimEncoderDelete(encoder);
                        return Data::EncoderError::InvalidInput;
                    }
                }
                else
                {
                    WebPPictureFree(&picture);
                    WebPAnimEncoderDelete(encoder);
                    return Data::EncoderError::NotSupported;
                }

                WebPConfig config;
                if (WebPConfigInit(&config) == 0)
                {
                    WebPPictureFree(&picture);
                    WebPAnimEncoderDelete(encoder);
                    return Data::EncoderError::InvalidInput;
                }

                config.quality = 90.0f;
                config.lossless = 0;

                if (WebPAnimEncoderAdd(encoder, &picture, timestamp, &config) == 0)
                {
                    WebPPictureFree(&picture);
                    WebPAnimEncoderDelete(encoder);
                    return Data::EncoderError::IoError;
                }

                WebPPictureFree(&picture);

                int const duration = frameInfo.durationMs.hasValue() ? frameInfo.durationMs.getValue() : 100;
                timestamp += duration;
            }

            if (WebPAnimEncoderAdd(encoder, nullptr, timestamp, nullptr) == 0)
            {
                WebPAnimEncoderDelete(encoder);
                return Data::EncoderError::IoError;
            }

            WebPData webpData;
            WebPDataInit(&webpData);

            if (WebPAnimEncoderAssemble(encoder, &webpData) == 0)
            {
                WebPAnimEncoderDelete(encoder);
                return Data::EncoderError::IoError;
            }

            if (outputStream->write(webpData.bytes, webpData.size) != webpData.size)
            {
                WebPDataClear(&webpData);
                WebPAnimEncoderDelete(encoder);
                return Data::EncoderError::IoError;
            }

            WebPDataClear(&webpData);
            WebPAnimEncoderDelete(encoder);
        }

        return makeSuccess<Data::EncoderError>();
    }
}
