#include "SpngImageDecoder.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Core/ScopeGuard.hpp"
#include "Mosaic/Storage/Stream.hpp"

#include <spng/spng.h>

namespace Mosaic
{
    namespace
    {
        inline bool hasPngSignature(uint8 const* p, usize n)
        {
            static constexpr uint8 kPngSignature[8] = {0x89u, 'P', 'N', 'G', 0x0Du, 0x0Au, 0x1Au, 0x0Au};
            return n >= 8 && std::memcmp(p, kPngSignature, 8) == 0;
        }
    }

    ErrorResult<Data::DecoderError> SpngImageDecoder::decode()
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

        int64 const len = source.stream->getLength();
        if (len <= 0)
        {
            return Data::DecoderError::InvalidData;
        }

        Vector<uint8> buffer;
        buffer.resize(static_cast<usize>(len));
        usize const read = source.stream->read(buffer.asMutablePointer(), buffer.getCount());

        if (read != buffer.getCount() || !hasPngSignature(buffer.asPointer(), buffer.getCount()))
        {
            return Data::DecoderError::UnsupportedFormat;
        }

        spng_ctx* ctx = spng_ctx_new(0);
        if (ctx == nullptr)
        {
            return Data::DecoderError::OutOfMemory;
        }

        auto guard = Core::makeScopeExit(
            [&]()
            {
                spng_ctx_free(ctx);
            });

        spng_set_crc_action(ctx, SPNG_CRC_USE, SPNG_CRC_USE);

        int rc = spng_set_png_buffer(ctx, buffer.asPointer(), buffer.getCount());
        if (rc != 0)
        {
            return Data::DecoderError::InvalidData;
        }

        struct spng_ihdr ihdr{};
        rc = spng_get_ihdr(ctx, &ihdr);
        if (rc != 0)
        {
            return Data::DecoderError::InvalidData;
        }

        size_t outSize = 0;
        rc = spng_decoded_image_size(ctx, SPNG_FMT_RGBA8, &outSize);
        if (rc != 0 || outSize == 0)
        {
            return Data::DecoderError::InvalidData;
        }

        imagePixels.resize(outSize);
        rc = spng_decode_image(ctx, imagePixels.asMutablePointer(), imagePixels.getCount(), SPNG_FMT_RGBA8, 0);
        if (rc != 0)
        {
            imagePixels.removeAll();
            return Data::DecoderError::InvalidData;
        }

        guard.release();

        image = makeUnique<Data::Image>();

        Data::ImageFrame imageFrame;
        imageFrame.image.width = static_cast<int>(ihdr.width);
        imageFrame.image.height = static_cast<int>(ihdr.height);
        imageFrame.image.channels = 4;
        imageFrame.image.bitDepth = 8;
        imageFrame.image.format = Data::PixelFormat::RGBA8;
        imageFrame.image.stride = static_cast<int>(static_cast<uint64>(ihdr.width) * 4ull);

        image->frames.append(std::move(imageFrame));

        return makeSuccess<Data::DecoderError>();
    }

    Result<Data::FrameBuffer, Data::DecoderError> SpngImageDecoder::getFrameBuffer(int frameIndex) const
    {
        if (image == nullptr || image->frames.isEmpty() || frameIndex != 0)
        {
            return Data::DecoderError::InvalidData;
        }
        auto const& img = image->frames.front().image;
        Data::FrameBuffer fb;
        fb.width = img.width;
        fb.height = img.height;
        fb.stride = img.stride;
        fb.format = img.format;
        fb.data = imagePixels.asPointer();
        return Result<Data::FrameBuffer, Data::DecoderError>::success(fb);
    }
}
