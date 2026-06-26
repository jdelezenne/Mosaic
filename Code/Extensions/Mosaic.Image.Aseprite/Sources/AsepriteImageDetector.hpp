#pragma once

#include "AsepriteFormat.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Data/DataSource.hpp"
#include "Mosaic/Data/DataType.hpp"

namespace Mosaic::Aseprite
{
    inline Optional<Data::DataType> asepriteImageDetector(Data::DataSource& source)
    {
        uint8 signature[6]{};
        usize const size = source.stream->read(signature, sizeof(signature));

        if (!hasAsepriteSignature(signature, size))
        {
            return nilOption;
        }

        return Data::DataType{
            .typeId = getTypeId<Data::Image>(),
            .extension = "aseprite",
            .mime = "image/x-aseprite",
            .uti = "com.aseprite.aseprite-image",
        };
    }
}

