#include "WindowsPalDecoder.hpp"

#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Storage/BinaryReader.hpp"

namespace Mosaic::Palettes
{
    ErrorResult<Data::DecoderError> WindowsPalDecoder::decode()
    {
        auto stream = getSource().stream;
        if (stream == nullptr)
        {
            MOSAIC_LOG_ERROR("PaletteDecoder", "Failed to open Windows PAL file");
            return Data::DecoderError::IoError;
        }

        BinaryReader reader(*stream, Ark::ByteOrder::LittleEndian);

        uint32 riffSignature;
        if (!reader.readUInt32(riffSignature))
        {
            MOSAIC_LOG_ERROR("PaletteDecoder", "Failed to read RIFF signature");
            return Data::DecoderError::IoError;
        }

        if (riffSignature != 0x46464952)
        {
            MOSAIC_LOG_ERROR("PaletteDecoder", "Invalid RIFF signature");
            return Data::DecoderError::InvalidData;
        }

        uint32 fileSize;
        if (!reader.readUInt32(fileSize))
        {
            MOSAIC_LOG_ERROR("PaletteDecoder", "Failed to read file size");
            return Data::DecoderError::IoError;
        }

        uint32 palSignature;
        if (!reader.readUInt32(palSignature))
        {
            MOSAIC_LOG_ERROR("PaletteDecoder", "Failed to read PAL signature");
            return Data::DecoderError::IoError;
        }

        if (palSignature != 0x204C4150)
        {
            MOSAIC_LOG_ERROR("PaletteDecoder", "Invalid PAL signature");
            return Data::DecoderError::InvalidData;
        }

        uint32 dataSignature;
        if (!reader.readUInt32(dataSignature))
        {
            MOSAIC_LOG_ERROR("PaletteDecoder", "Failed to read data signature");
            return Data::DecoderError::IoError;
        }

        if (dataSignature != 0x61746164)
        {
            MOSAIC_LOG_ERROR("PaletteDecoder", "Invalid data signature");
            return Data::DecoderError::InvalidData;
        }

        uint32 dataSize;
        if (!reader.readUInt32(dataSize))
        {
            MOSAIC_LOG_ERROR("PaletteDecoder", "Failed to read data size");
            return Data::DecoderError::IoError;
        }

        uint16 version;
        if (!reader.readUInt16(version))
        {
            MOSAIC_LOG_ERROR("PaletteDecoder", "Failed to read version");
            return Data::DecoderError::IoError;
        }

        if (version != 0x0300)
        {
            MOSAIC_LOG_ERROR("PaletteDecoder", "Unsupported PAL version");
            return Data::DecoderError::InvalidData;
        }

        uint16 colorCount;
        if (!reader.readUInt16(colorCount))
        {
            MOSAIC_LOG_ERROR("PaletteDecoder", "Failed to read color count");
            return Data::DecoderError::IoError;
        }

        if (colorCount == 0 || colorCount > 256)
        {
            MOSAIC_LOG_ERROR("PaletteDecoder", "Invalid color count: {}", colorCount);
            return Data::DecoderError::InvalidData;
        }

        palette = Mosaic::makeUnique<Data::Palette>();
        palette->format = Data::PaletteFormat::RGBA8;
        palette->colorSpace = Data::ColorSpace::sRGB;

        Vector<Color> colors;
        colors.reserve(colorCount);

        for (uint16 i = 0; i < colorCount; ++i)
        {
            uint8 r;
            uint8 g;
            uint8 b;
            uint8 flags;

            if (!reader.readUInt8(r) || !reader.readUInt8(g) || !reader.readUInt8(b) || !reader.readUInt8(flags))
            {
                MOSAIC_LOG_ERROR("PaletteDecoder", "Failed to read color entry");
                return Data::DecoderError::IoError;
            }

            colors.append(Color(r, g, b, 255));
        }

        *palette = Data::Palette::fromColors(colors, Data::PaletteFormat::RGBA8);
        palette->colorSpace = Data::ColorSpace::sRGB;

        return makeSuccess<Data::DecoderError>();
    }
}
