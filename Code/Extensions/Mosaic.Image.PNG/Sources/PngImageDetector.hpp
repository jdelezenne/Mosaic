#pragma once

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Data/DataSource.hpp"
#include "Mosaic/Storage/Stream.hpp"

namespace Mosaic::Png
{
    inline Optional<Data::DataType> pngImageDetector(Data::DataSource& source)
    {
        uint8 signature[8]{};
        usize const size = source.stream->read(signature, sizeof(signature));

        bool match = (size == sizeof(signature) && signature[0] == 0x89u && signature[1] == 'P' && signature[2] == 'N' && signature[3] == 'G' && signature[4] == 0x0Du && signature[5] == 0x0Au && signature[6] == 0x1Au && signature[7] == 0x0Au);
        if (!match)
        {
            return std::nullopt;
        }

        return Data::DataType{
            MOSAIC_TYPE_ID(Data::Image),
            "png",
            "image/png",
            "public.png",
        };
    }
}
