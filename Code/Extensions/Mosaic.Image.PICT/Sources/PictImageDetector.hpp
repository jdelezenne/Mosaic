#pragma once

#include "PictFormat.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Data/DataSource.hpp"
#include "Mosaic/Data/DataType.hpp"

namespace Mosaic::Pict
{
    inline Optional<Data::DataType> pictImageDetector(Data::DataSource& source)
    {
        uint8 buffer[HeaderSize + sizeof(PictHeader) + 2];
        usize const size = source.stream->read(buffer, sizeof(buffer));

        if (hasPictSignature(buffer, size))
        {
            return Data::DataType{
                .typeId = getTypeId<Data::Image>(),
                .extension = "pict",
                .mime = "image/x-pict",
                .uti = "com.apple.pict",
            };
        }

        return nilOption;
    }
}

