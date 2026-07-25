#include "GplPaletteDecoder.hpp"

#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/StringReader.hpp"

#include <sstream>

namespace Mosaic::Palettes
{
    ErrorResult<Data::DecoderError> GplPaletteDecoder::decode()
    {
        auto stream = getSource().stream;
        if (stream == nullptr)
        {
            MOSAIC_LOG_ERROR("PaletteDecoder", "Failed to open GPL file");
            return Data::DecoderError::IoError;
        }

        int64 const fileSize = stream->getLength();
        Vector<uint8> buffer;
        buffer.resize(static_cast<usize>(fileSize));

        if (stream->read(buffer.asMutablePointer(), buffer.getCount()) != buffer.getCount())
        {
            MOSAIC_LOG_ERROR("PaletteDecoder", "Failed to read GPL file");
            return Data::DecoderError::IoError;
        }

        String content(reinterpret_cast<char const*>(buffer.asPointer()), fileSize);
        StringReader reader(content);

        String line;
        if (!reader.readLine(line))
        {
            MOSAIC_LOG_ERROR("PaletteDecoder", "Failed to read GPL header");
            return Data::DecoderError::InvalidData;
        }

        if (line != "GIMP Palette")
        {
            MOSAIC_LOG_ERROR("PaletteDecoder", "Invalid GPL header");
            return Data::DecoderError::InvalidData;
        }

        palette = Mosaic::makeUnique<Data::Palette>();
        palette->format = Data::PaletteFormat::RGB8;
        palette->colorSpace = Data::ColorSpace::sRGB;

        Vector<Color> colors;

        while (reader.readLine(line))
        {
            if (line.isEmpty() || line[0] == '#')
            {
                continue;
            }

            if (line.startsWith("Name:") || line.startsWith("Columns:"))
            {
                continue;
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
