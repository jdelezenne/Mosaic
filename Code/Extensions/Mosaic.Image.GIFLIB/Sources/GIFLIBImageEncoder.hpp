#pragma once

#include "Mosaic/Data/Encoder.hpp"

namespace Mosaic::GIFLIB
{
    class GIFLIBImageEncoder final : public Data::Encoder
    {
    public:
        ErrorResult<Data::EncoderError> encode() override;
    };
}

