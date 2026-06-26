#pragma once

#include "PcxFormat.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Data/Decoder.hpp"

namespace Mosaic::Pcx
{
    inline Optional<Data::DataType> pcxImageDetector(Data::DataSource& source)
    {
        uint8 header[3]{};
        usize const size = source.stream->read(header, sizeof(header));

        if (hasPcxSignature(header, size))
        {
            return Data::DataType{
                .typeId = getTypeId<Data::Image>(),
                .extension = "pcx",
                .mime = "image/x-pcx",
                .uti = "com.zsoft.pcx",
            };
        }

        return nilOption;
    }
}
