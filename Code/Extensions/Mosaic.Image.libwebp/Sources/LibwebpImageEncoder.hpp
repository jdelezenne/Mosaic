#pragma once

#include "Mosaic/Data/Encoder.hpp"

namespace Mosaic::libwebp
{
    class libwebpImageEncoder final : public Data::Encoder
    {
    public:
        ErrorResult<Data::EncoderError> encode() override;
    };
}

