#pragma once

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Data/ImageDecoder.hpp"

namespace Mosaic
{
    class IcoImageDecoder final : public ImageDecoder
    {
    public:
        ~IcoImageDecoder() override = default;

    private:
        UniquePtr<Data::Image> image;
        Vector<Vector<uint8>> imagePixelBuffers;

    public:
        Data::Image const* getImage() const override
        {
            return image.get();
        }

        ErrorResult<Data::DecoderError> decode() override;
        Result<Data::FrameBuffer, Data::DecoderError> getFrameBuffer(int frameIndex) const override;
    };
}
