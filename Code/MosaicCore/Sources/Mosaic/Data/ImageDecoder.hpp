#pragma once

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Data/Decoder.hpp"

namespace Mosaic::Data
{
    struct FrameBuffer final
    {
        int width = 0;
        int height = 0;
        int stride = 0;
        PixelFormat format = PixelFormat::Unknown;
        uint8 const* data = nullptr;
    };
}

namespace Mosaic
{
    class ImageDecoder : public Data::Decoder
    {
    public:
        virtual ~ImageDecoder() = default;

        TypeId getTypeId() const override
        {
            return MOSAIC_TYPE_ID(Data::Image);
        }

        void const* getData() const override
        {
            return getImage();
        }

        virtual Data::Image const* getImage() const = 0;

        virtual int getFrameCount() const
        {
            return getImage() != nullptr ? static_cast<int>(getImage()->frames.getCount()) : 0;
        }

        virtual Result<Data::FrameBuffer, Data::DecoderError> getFrameBuffer(int frameIndex) const = 0;
    };
}
