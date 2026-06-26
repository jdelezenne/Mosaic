#pragma once

#include "Mosaic/Data/Encoder.hpp"

namespace Mosaic
{
    class StbImageEncoder final : public Data::Encoder
    {
    public:
        ErrorResult<Data::EncoderError> encode() override;
    };
}
