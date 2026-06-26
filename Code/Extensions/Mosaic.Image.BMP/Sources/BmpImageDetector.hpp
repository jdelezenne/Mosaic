#pragma once

#include "BmpFormat.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Data/Decoder.hpp"

namespace Mosaic::Bmp
{
    inline Optional<Data::DataType> bmpImageDetector(Data::DataSource& source)
    {
        uint8 signature[2]{};
        usize const size = source.stream->read(signature, sizeof(signature));

        if (!hasBmpSignature(signature, size))
        {
            return nilOption;
        }

        return Data::DataType{
            .typeId = getTypeId<Data::Image>(),
            .extension = "bmp",
            .mime = "image/bmp",
            .uti = "com.microsoft.bmp",
        };
    }
}
