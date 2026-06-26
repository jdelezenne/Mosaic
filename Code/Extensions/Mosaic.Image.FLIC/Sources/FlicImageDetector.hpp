#pragma once

#include "FlicFormat.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Data/Decoder.hpp"

namespace Mosaic::Flic
{
    inline Optional<Data::DataType> flicImageDetector(Data::DataSource& source)
    {
        uint8 header[8]{};
        usize const size = source.stream->read(header, sizeof(header));

        if (hasFlicSignature(header, size))
        {
            return Data::DataType{
                .typeId = getTypeId<Data::Image>(),
                .extension = "flc",
                .mime = "video/x-flic",
            };
        }

        return nilOption;
    }
}
