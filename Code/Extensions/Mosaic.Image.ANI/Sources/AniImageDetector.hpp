#pragma once

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Data/DataSource.hpp"
#include "Mosaic/Storage/Stream.hpp"

namespace Mosaic
{
    inline Optional<Data::DataType> aniImageDetector(Data::DataSource& source)
    {
        uint8 hdr[12] = {};
        usize const size = source.stream->read(hdr, sizeof(hdr));

        if (size < sizeof(hdr))
        {
            return nilOption;
        }

        bool riff = (hdr[0] == 'R' && hdr[1] == 'I' && hdr[2] == 'F' && hdr[3] == 'F' && hdr[8] == 'A' && hdr[9] == 'C' && hdr[10] == 'O' && hdr[11] == 'N');
        if (!riff)
        {
            return nilOption;
        }

        return Data::DataType{
            .typeId = MOSAIC_TYPE_ID(Data::Image),
            .extension = "ani",
            .mime = "image/ani",
            .uti = "com.microsoft.ani",
        };
    }
}
