#include "ActPaletteDecoder.hpp"

#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Storage/BinaryReader.hpp"

namespace Mosaic::Palettes
{
    ErrorResult<Data::DecoderError> ActPaletteDecoder::decode()
    {
        auto stream = getSource().stream;
        if (stream == nullptr)
        {
            MOSAIC_LOG_ERROR("PaletteDecoder", "Failed to open ACT file");
            return Data::DecoderError::IoError;
        }

        int64 const fileSize = stream->getLength();
        if (fileSize != 768 && fileSize != 772)
        {
            MOSAIC_LOG_ERROR("PaletteDecoder", "Invalid ACT file size: {}", fileSize);
            return Data::DecoderError::InvalidData;
        }

        BinaryReader reader(*stream, Ark::ByteOrder::LittleEndian);

        palette = Mosaic::makeUnique<Data::Palette>();
        palette->format = Data::PaletteFormat::RGB8;
        palette->colorSpace = Data::ColorSpace::sRGB;

        Vector<uint8> colorData;
        colorData.resize(768);

        if (!reader.readBytes(colorData.asMutablePointer(), 768))
        {
            MOSAIC_LOG_ERROR("PaletteDecoder", "Failed to read ACT color data");
            return Data::DecoderError::IoError;
        }

        usize colorCount = 256;

        if (fileSize == 772)
        {
            uint16 numColors;
            if (!reader.readUInt16(numColors))
            {
                MOSAIC_LOG_ERROR("PaletteDecoder", "Failed to read color count");
                return Data::DecoderError::IoError;
            }

            colorCount = static_cast<usize>(numColors);
            if (colorCount > 256)
            {
                colorCount = 256;
            }
        }

        palette->colorCount = colorCount;
        palette->data = std::move(colorData);

        return makeSuccess<Data::DecoderError>();
    }
}
