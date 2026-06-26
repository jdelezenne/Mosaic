#include "BmpImageDecoder.hpp"
#include "BmpDib.hpp"
#include "BmpFormat.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"

namespace Mosaic::Bmp
{
    ErrorResult<Data::DecoderError> BmpImageDecoder::decode()
    {
        if (image != nullptr)
        {
            return makeSuccess<Data::DecoderError>();
        }

        auto& source = getSource();
        auto s = source.stream;
        if (s == nullptr || s->canRead() == false)
        {
            return Data::DecoderError::InvalidData;
        }

        int64 const length = s->getLength();
        if (length <= 0)
        {
            return Data::DecoderError::InvalidData;
        }

        Vector<uint8> data;
        data.resize(static_cast<usize>(length));
        usize const readbytes = s->read(data.asMutablePointer(), data.getCount());

        if (readbytes != data.getCount())
        {
            return Data::DecoderError::IoError;
        }

        if (data.getCount() < 54 || !hasBmpSignature(data.asPointer(), data.getCount()))
        {
            return Data::DecoderError::UnsupportedFormat;
        }

        Bmp::FileHeader fh = {};
        std::memcpy(&fh, data.asMutablePointer(), std::min<usize>(sizeof(fh), data.getCount()));
        if (14u >= data.getCount())
        {
            return Data::DecoderError::InvalidData;
        }

        BmpDibResult dib = decodeBmpDib(data.asPointer() + 14, data.getCount() - 14, Optional<uint32>{});
        if (dib.success == false)
        {
            return Data::DecoderError::InvalidData;
        }

        image = makeUnique<Data::Image>();
        Data::ImageFrame meta;
        meta.image = dib.image;
        image->frames.append(meta);

        imageBuffer = std::move(dib.pixels);
        return makeSuccess<Data::DecoderError>();
    }

    Result<Data::FrameBuffer, Data::DecoderError> BmpImageDecoder::getFrameBuffer(int frameIndex) const
    {
        if (image == nullptr || frameIndex != 0)
        {
            return makeError(Data::DecoderError::InvalidData);
        }
        auto const& img = image->frames.front().image;
        Data::FrameBuffer fb;
        fb.width = img.width;
        fb.height = img.height;
        fb.stride = img.stride;
        fb.format = img.format;
        fb.data = imageBuffer.asPointer();
        return Result<Data::FrameBuffer, Data::DecoderError>::success(fb);
    }
}
