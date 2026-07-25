#pragma once

#include "Mosaic/Core/Foundation.hpp"

#include <cstdint>

namespace Mosaic
{
    bool saveRgbaPng(String const& filePath, uint8_t const* rgbaPixels, int width, int height);
}
