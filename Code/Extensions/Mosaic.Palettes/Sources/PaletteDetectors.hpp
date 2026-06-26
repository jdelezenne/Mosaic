#pragma once

#include "Mosaic/Data/DataSource.hpp"
#include "Mosaic/Data/DataType.hpp"

namespace Mosaic::Palettes
{
    Optional<Data::DataType> asePaletteDetector(Data::DataSource& source);
    Optional<Data::DataType> actPaletteDetector(Data::DataSource& source);
    Optional<Data::DataType> gplPaletteDetector(Data::DataSource& source);
    Optional<Data::DataType> jascPalDetector(Data::DataSource& source);
    Optional<Data::DataType> windowsPalDetector(Data::DataSource& source);
}
