#include "PaletteDetectors.hpp"

#include "Mosaic/Builtins/Data/Palette.hpp"
#include "Mosaic/Storage/BinaryReader.hpp"

namespace Mosaic::Palettes
{
    Optional<Data::DataType> asePaletteDetector(Data::DataSource& source)
    {
        auto stream = source.stream;
        if (stream == nullptr)
        {
            return nilOption;
        }

        BinaryReader reader(*stream, Ark::ByteOrder::BigEndian);

        uint32 signature;
        if (!reader.readUInt32(signature))
        {
            return nilOption;
        }

        if (signature != 0x41534546)
        {
            return nilOption;
        }

        return Data::DataType{
            MOSAIC_TYPE_ID(Data::Palette),
            {"ase"},
        };
    }

    Optional<Data::DataType> actPaletteDetector(Data::DataSource& source)
    {
        auto stream = source.stream;
        if (stream == nullptr)
        {
            return nilOption;
        }

        int64 const fileSize = stream->getLength();
        if (fileSize != 768 && fileSize != 772)
        {
            return nilOption;
        }

        return Data::DataType{
            MOSAIC_TYPE_ID(Data::Palette),
            {"act"},
        };
    }

    Optional<Data::DataType> gplPaletteDetector(Data::DataSource& source)
    {
        auto stream = source.stream;
        if (stream == nullptr)
        {
            return nilOption;
        }

        char header[12];
        if (stream->read(header, 12) != 12)
        {
            return nilOption;
        }

        if (std::memcmp(header, "GIMP Palette", 12) != 0)
        {
            return nilOption;
        }

        return Data::DataType{
            MOSAIC_TYPE_ID(Data::Palette),
            {"gpl"},
        };
    }

    Optional<Data::DataType> jascPalDetector(Data::DataSource& source)
    {
        auto stream = source.stream;
        if (stream == nullptr)
        {
            return nilOption;
        }

        char header[8];
        if (stream->read(header, 8) != 8)
        {
            return nilOption;
        }

        if (std::memcmp(header, "JASC-PAL", 8) != 0)
        {
            return nilOption;
        }

        return Data::DataType{
            MOSAIC_TYPE_ID(Data::Palette),
            {"pal"},
        };
    }

    Optional<Data::DataType> windowsPalDetector(Data::DataSource& source)
    {
        auto stream = source.stream;
        if (stream == nullptr)
        {
            return nilOption;
        }

        BinaryReader reader(*stream, Ark::ByteOrder::LittleEndian);

        uint32 riffSignature;
        if (!reader.readUInt32(riffSignature))
        {
            return nilOption;
        }

        if (riffSignature != 0x46464952)
        {
            return nilOption;
        }

        uint32 fileSize;
        if (!reader.readUInt32(fileSize))
        {
            return nilOption;
        }

        uint32 palSignature;
        if (!reader.readUInt32(palSignature))
        {
            return nilOption;
        }

        if (palSignature != 0x204C4150)
        {
            return nilOption;
        }

        return Data::DataType{
            MOSAIC_TYPE_ID(Data::Palette),
            {"pal"},
        };
    }
}
