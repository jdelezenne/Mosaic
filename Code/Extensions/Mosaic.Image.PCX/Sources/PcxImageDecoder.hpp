#pragma once

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Data/ImageDecoder.hpp"

namespace Mosaic::Pcx
{
    class PcxImageDecoder final : public ImageDecoder
    {
    private:
        UniquePtr<Data::Image> image;
        Vector<uint8> imageBuffer;
        
    public:
        Data::Image const* getImage() const override
        {
            return image.get();
        }
        
        ErrorResult<Data::DecoderError> decode() override;
        Result<Data::FrameBuffer, Data::DecoderError> getFrameBuffer(int frameIndex) const override;
    };
}
