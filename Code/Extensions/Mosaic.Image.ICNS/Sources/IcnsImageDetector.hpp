#pragma once

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Core/ByteOrder.hpp"
#include "Mosaic/Data/DataSource.hpp"
#include "Mosaic/Storage/Stream.hpp"

namespace Mosaic::Icns
{
    inline Optional<Data::DataType> icnsImageDetector(Data::DataSource& source)
    {
        uint8 header[8] = {};
        usize const size = source.stream->read(header, sizeof(header));

        if (size < sizeof(header))
        {
            return nilOption;
        }

        bool match = (header[0] == 'i' && header[1] == 'c' && header[2] == 'n' && header[3] == 's');
        if (!match)
        {
            return nilOption;
        }

        return Data::DataType{
            .typeId = MOSAIC_TYPE_ID(Data::Image),
            .extension = "icns",
            .mime = "image/icns",
            .uti = "com.apple.icns",
        };
    }
}
