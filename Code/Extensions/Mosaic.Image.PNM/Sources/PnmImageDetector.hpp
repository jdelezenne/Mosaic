#pragma once

#include "PnmFormat.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Data/DataSource.hpp"
#include "Mosaic/Data/DataType.hpp"

namespace Mosaic::Pnm
{
    inline Optional<Data::DataType> pnmImageDetector(Data::DataSource& source)
    {
        uint8 header[2]{};
        usize const size = source.stream->read(header, sizeof(header));

        if (isPnmSignature(header, size))
        {
            FormatType const format = getFormatType(header[1]);

            String extension;
            String mime;
            String uti;

            switch (format)
            {
                case FormatType::Pbm:
                    extension = "pbm";
                    mime = "image/x-portable-bitmap";
                    uti = "public.pbm";
                    break;

                case FormatType::Pgm:
                    extension = "pgm";
                    mime = "image/x-portable-graymap";
                    uti = "public.pgm";
                    break;

                case FormatType::Ppm:
                    extension = "ppm";
                    mime = "image/x-portable-pixmap";
                    uti = "public.ppm";
                    break;

                case FormatType::Pam:
                    extension = "pam";
                    mime = "image/x-portable-arbitrarymap";
                    uti = "public.pam";
                    break;

                default:
                    return nilOption;
            }

            return Data::DataType{
                .typeId = getTypeId<Data::Image>(),
                .extension = extension,
                .mime = mime,
                .uti = uti,
            };
        }

        return nilOption;
    }
}

