#pragma once

#include "Mosaic/Data/Encoder.hpp"

namespace Mosaic::Pcx
{
    class PcxImageEncoder final : public Data::Encoder
    {
    public:
        ErrorResult<Data::EncoderError> encode() override;
    };
}
