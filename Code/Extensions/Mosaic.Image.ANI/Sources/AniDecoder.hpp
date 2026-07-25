#pragma once

#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Data/ImageDecoder.hpp"

namespace Mosaic
{
    class AniDecoder final : public ImageDecoder
    {
    private:
        UniquePtr<Data::Image> image;
        Vector<Vector<uint8>> imagePixelBuffers;

    public:
        Data::Image const* getImage() const override;
        int getFrameCount() const override;

        ErrorResult<Data::DecoderError> decode() override;
        Result<Data::FrameBuffer, Data::DecoderError> getFrameBuffer(int frameIndex) const override;
    };
}
