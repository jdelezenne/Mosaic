#include "AsePaletteDecoder.hpp"
#include "AseFormat.hpp"

#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Storage/BinaryReader.hpp"

namespace Mosaic::Palettes
{
    ErrorResult<Data::DecoderError> AsePaletteDecoder::decode()
    {
        auto stream = getSource().stream;
        if (stream == nullptr)
        {
            MOSAIC_LOG_ERROR("PaletteDecoder", "Failed to open ASE file");
            return Data::DecoderError::IoError;
        }

        BinaryReader reader(*stream, Ark::ByteOrder::BigEndian);

        uint32 signature;
        if (!reader.readUInt32(signature))
        {
            MOSAIC_LOG_ERROR("PaletteDecoder", "Failed to read ASE signature");
            return Data::DecoderError::IoError;
        }

        if (signature != Ase::aseSignature)
        {
            MOSAIC_LOG_ERROR("PaletteDecoder", "Invalid ASE signature");
            return Data::DecoderError::InvalidData;
        }

        uint16 versionMajor;
        uint16 versionMinor;
        if (!reader.readUInt16(versionMajor) || !reader.readUInt16(versionMinor))
        {
            MOSAIC_LOG_ERROR("PaletteDecoder", "Failed to read ASE version");
            return Data::DecoderError::IoError;
        }

        uint32 blockCount;
        if (!reader.readUInt32(blockCount))
        {
            MOSAIC_LOG_ERROR("PaletteDecoder", "Failed to read ASE block count");
            return Data::DecoderError::IoError;
        }

        palette = Mosaic::makeUnique<Data::Palette>();
        palette->format = Data::PaletteFormat::RGBA8;
        palette->colorSpace = Data::ColorSpace::sRGB;

        Vector<Color> colors;
        colors.reserve(blockCount);

        for (uint32 i = 0; i < blockCount; ++i)
        {
            int64 const blockStartPos = reader.getPosition();

            uint16 blockType;
            if (!reader.readUInt16(blockType))
            {
                MOSAIC_LOG_ERROR("PaletteDecoder", "Failed to read block type at position {}", blockStartPos);
                return Data::DecoderError::IoError;
            }

            uint32 blockLength;
            if (!reader.readUInt32(blockLength))
            {
                MOSAIC_LOG_ERROR("PaletteDecoder", "Failed to read block length");
                return Data::DecoderError::IoError;
            }

            int64 const nextBlockPos = reader.getPosition() + static_cast<int64>(blockLength);

            if (blockType == Ase::blockTypeColorGroup)
            {
                if (!reader.seek(nextBlockPos, StreamSeekOrigin::Begin))
                {
                    MOSAIC_LOG_ERROR("PaletteDecoder", "Failed to skip color group block");
                    return Data::DecoderError::IoError;
                }
                continue;
            }

            if (blockType != Ase::blockTypeColorEntry)
            {
                if (!reader.seek(nextBlockPos, StreamSeekOrigin::Begin))
                {
                    MOSAIC_LOG_ERROR("PaletteDecoder", "Failed to skip unknown block");
                    return Data::DecoderError::IoError;
                }
                continue;
            }

            uint16 nameLength;
            if (!reader.readUInt16(nameLength))
            {
                MOSAIC_LOG_ERROR("PaletteDecoder", "Failed to read name length");
                return Data::DecoderError::IoError;
            }

            Vector<uint8> nameBuffer;
            nameBuffer.resize(static_cast<usize>(nameLength) * 2);
            if (!reader.readBytes(nameBuffer.asMutablePointer(), nameBuffer.getCount()))
            {
                MOSAIC_LOG_ERROR("PaletteDecoder", "Failed to read name");
                return Data::DecoderError::IoError;
            }

            uint32 colorSpace;
            if (!reader.readUInt32(colorSpace))
            {
                MOSAIC_LOG_ERROR("PaletteDecoder", "Failed to read color space");
                return Data::DecoderError::IoError;
            }

            if (colorSpace == Ase::colorSpaceRgb)
            {
                float r;
                float g;
                float b;
                if (!reader.readFloat(r) || !reader.readFloat(g) || !reader.readFloat(b))
                {
                    MOSAIC_LOG_ERROR("PaletteDecoder", "Failed to read RGB color");
                    return Data::DecoderError::IoError;
                }

                colors.append(Color(static_cast<uint8>(r * 255.0f), static_cast<uint8>(g * 255.0f), static_cast<uint8>(b * 255.0f), 255));

                uint16 colorType;
                if (!reader.readUInt16(colorType))
                {
                    MOSAIC_LOG_ERROR("PaletteDecoder", "Failed to read color type");
                    return Data::DecoderError::IoError;
                }
            }
            else if (colorSpace == Ase::colorSpaceGray)
            {
                float gray;
                if (!reader.readFloat(gray))
                {
                    MOSAIC_LOG_ERROR("PaletteDecoder", "Failed to read gray color");
                    return Data::DecoderError::IoError;
                }

                uint8 const grayValue = static_cast<uint8>(gray * 255.0f);
                colors.append(Color(grayValue, grayValue, grayValue, 255));

                uint16 colorType;
                if (!reader.readUInt16(colorType))
                {
                    MOSAIC_LOG_ERROR("PaletteDecoder", "Failed to read color type");
                    return Data::DecoderError::IoError;
                }
            }
            else
            {
                if (!reader.seek(nextBlockPos, StreamSeekOrigin::Begin))
                {
                    MOSAIC_LOG_ERROR("PaletteDecoder", "Failed to skip unsupported color space");
                    return Data::DecoderError::IoError;
                }
            }
        }

        *palette = Data::Palette::fromColors(colors, Data::PaletteFormat::RGBA8);
        palette->colorSpace = Data::ColorSpace::sRGB;

        return makeSuccess<Data::DecoderError>();
    }
}
