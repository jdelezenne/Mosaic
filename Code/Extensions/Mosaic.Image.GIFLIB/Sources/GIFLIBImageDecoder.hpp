#pragma once

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Data/ImageDecoder.hpp"

namespace Mosaic::GIFLIB
{
    class GIFLIBImageDecoder final : public ImageDecoder
    {
    private:
        UniquePtr<Data::Image> image;
        Vector<Vector<uint8>> frameBuffers;
        Vector<int> frameDelays;

    public:
        Data::Image const* getImage() const override
        {
            return image.get();
        }

        ErrorResult<Data::DecoderError> decode() override;
        Result<Data::FrameBuffer, Data::DecoderError> getFrameBuffer(int frameIndex) const override;
    };
}
