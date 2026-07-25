#include "JascPalDecoder.hpp"

#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/StringReader.hpp"

#include <sstream>

namespace Mosaic::Palettes
{
    ErrorResult<Data::DecoderError> JascPalDecoder::decode()
    {
        auto stream = getSource().stream;
        if (stream == nullptr)
        {
            MOSAIC_LOG_ERROR("PaletteDecoder", "Failed to open JASC-PAL file");
            return Data::DecoderError::IoError;
        }

        int64 const fileSize = stream->getLength();
        Vector<uint8> buffer;
        buffer.resize(static_cast<usize>(fileSize));

        if (stream->read(buffer.asMutablePointer(), buffer.getCount()) != buffer.getCount())
        {
            MOSAIC_LOG_ERROR("PaletteDecoder", "Failed to read JASC-PAL file");
            return Data::DecoderError::IoError;
        }

        String content(reinterpret_cast<char const*>(buffer.asPointer()), fileSize);
        StringReader reader(content);

        String line;
        if (!reader.readLine(line))
        {
            MOSAIC_LOG_ERROR("PaletteDecoder", "Failed to read JASC-PAL header");
            return Data::DecoderError::InvalidData;
        }

        if (line != "JASC-PAL")
        {
            MOSAIC_LOG_ERROR("PaletteDecoder", "Invalid JASC-PAL header");
            return Data::DecoderError::InvalidData;
        }

        if (!reader.readLine(line))
        {
            MOSAIC_LOG_ERROR("PaletteDecoder", "Failed to read JASC-PAL version");
            return Data::DecoderError::InvalidData;
        }

        if (line != "0100")
        {
            MOSAIC_LOG_ERROR("PaletteDecoder", "Unsupported JASC-PAL version");
            return Data::DecoderError::InvalidData;
        }

        if (!reader.readLine(line))
        {
            MOSAIC_LOG_ERROR("PaletteDecoder", "Failed to read color count");
            return Data::DecoderError::InvalidData;
        }

        int colorCount = 0;
        std::istringstream countStream{std::string(line)};
        if (!(countStream >> colorCount) || colorCount <= 0 || colorCount > 256)
        {
            MOSAIC_LOG_ERROR("PaletteDecoder", "Invalid color count");
            return Data::DecoderError::InvalidData;
        }

        palette = Mosaic::makeUnique<Data::Palette>();
        palette->format = Data::PaletteFormat::RGB8;
        palette->colorSpace = Data::ColorSpace::sRGB;

        Vector<Color> colors;
        colors.reserve(static_cast<usize>(colorCount));

        for (int i = 0; i < colorCount; ++i)
        {
            if (!reader.readLine(line))
            {
                break;
            }

            std::istringstream lineStream{std::string(line)};
            int r;
            int g;
            int b;

            if (lineStream >> r >> g >> b)
            {
                if (r >= 0 && r <= 255 && g >= 0 && g <= 255 && b >= 0 && b <= 255)
                {
                    colors.append(Color(static_cast<uint8>(r), static_cast<uint8>(g), static_cast<uint8>(b), 255));
                }
            }
        }

        *palette = Data::Palette::fromColors(colors, Data::PaletteFormat::RGB8);
        palette->colorSpace = Data::ColorSpace::sRGB;

        return makeSuccess<Data::DecoderError>();
    }
}
