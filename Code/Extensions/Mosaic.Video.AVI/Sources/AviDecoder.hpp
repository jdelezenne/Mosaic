#pragma once

#include "Mosaic/Builtins/Data/Video.hpp"
#include "Mosaic/Data/Decoder.hpp"

namespace Mosaic::Avi
{
    class AviDecoder final : public Data::Decoder
    {
    private:
        Data::Video video;

    public:
        ErrorResult<Data::DecoderError> decode() override;

        TypeId getTypeId() const override
        {
            return MOSAIC_TYPE_ID(Data::Video);
        }

        void const* getData() const override
        {
            return &video;
        }
    };
}
