#include "Mosaic/Builtins/Data/Audio.hpp"

namespace Mosaic::Data
{
    MOSAIC_ENUM_TYPE(SampleFormat);
    MOSAIC_ENUM_VALUE(SampleFormat, Unknown);
    MOSAIC_ENUM_VALUE(SampleFormat, Int8);
    MOSAIC_ENUM_VALUE(SampleFormat, Int16);
    MOSAIC_ENUM_VALUE(SampleFormat, Int24);
    MOSAIC_ENUM_VALUE(SampleFormat, Int32);
    MOSAIC_ENUM_VALUE(SampleFormat, Float32);
    MOSAIC_ENUM_VALUE(SampleFormat, Float64);
}

MOSAIC_REGISTER_ENUM_TYPE(Mosaic::Data::SampleFormat)

