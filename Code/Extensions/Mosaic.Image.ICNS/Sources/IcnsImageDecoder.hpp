#pragma once

#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Data/ImageDecoder.hpp"

namespace Mosaic::Icns
{
    class IcnsImageDecoder final : public ImageDecoder
    {
    public:
        ~IcnsImageDecoder() override = default;

    private:
        UniquePtr<Data::Image> image;
        Vector<Vector<uint8>> imagePixels;

    public:
        Data::Image const* getImage() const override
        {
            return image.get();
        }

        ErrorResult<Data::DecoderError> decode() override;
        Result<Data::FrameBuffer, Data::DecoderError> getFrameBuffer(int frameIndex) const override;
    };
}
