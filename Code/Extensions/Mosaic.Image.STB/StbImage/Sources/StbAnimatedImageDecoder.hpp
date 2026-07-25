#pragma once

#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Data/ImageDecoder.hpp"

namespace Mosaic
{
    class StbAnimatedImageDecoder final : public ImageDecoder
    {
    private:
        UniquePtr<Data::Image> image;
        Vector<Vector<uint8>> imagePixelBuffers;

    public:
        ~StbAnimatedImageDecoder() override = default;

        Data::Image const* getImage() const override
        {
            return image.get();
        }

        int getFrameCount() const override
        {
            return image ? static_cast<int>(image->frames.getCount()) : 0;
        }

        ErrorResult<Data::DecoderError> decode() override;
        Result<Data::FrameBuffer, Data::DecoderError> getFrameBuffer(int frameIndex) const override;
    };
}
