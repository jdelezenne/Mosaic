#include "PcxImageDecoder.hpp"
#include "PcxFormat.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Builtins/Data/StandardPalettes.hpp"

namespace Mosaic::Pcx
{
    namespace
    {
        bool decompressPcxRle(uint8 const* source, usize sourceSize, uint8* destination, usize destinationSize)
        {
            usize sourcePosition = 0;
            usize destinationPosition = 0;

            while (sourcePosition < sourceSize && destinationPosition < destinationSize)
            {
                uint8 const byte = source[sourcePosition++];

                if ((byte & 0xC0) == 0xC0)
                {
                    uint8 const count = byte & 0x3F;

                    if (sourcePosition >= sourceSize)
                    {
                        return false;
                    }

                    uint8 const value = source[sourcePosition++];

                    for (uint8 i = 0; i < count && destinationPosition < destinationSize; ++i)
                    {
                        destination[destinationPosition++] = value;
                    }
                }
                else
                {
                    destination[destinationPosition++] = byte;
                }
            }

            return destinationPosition == destinationSize;
        }

        void convertPlanarToRgb8(uint8 const* source, uint8* destination, int width, int height, int stride, int planeCount)
        {
            int const planeSize = stride * height;

            for (int y = 0; y < height; ++y)
            {
                for (int x = 0; x < width; ++x)
                {
                    uint8 r = 0, g = 0, b = 0;

                    if (planeCount >= 3)
                    {
                        r = source[0 * planeSize + y * stride + x];
                        g = source[1 * planeSize + y * stride + x];
                        b = source[2 * planeSize + y * stride + x];
                    }

                    int const outIndex = (y * width + x) * 3;
                    destination[outIndex + 0] = r;
                    destination[outIndex + 1] = g;
                    destination[outIndex + 2] = b;
                }
            }
        }

        void convertPlanarToPacked(uint8 const* source, uint8* destination, int width, int height, int stride, int bitsPerPlane, int planeCount)
        {
            int const bitsPerPixel = bitsPerPlane * planeCount;

            if (bitsPerPixel == 1)
            {
                for (int y = 0; y < height; ++y)
                {
                    for (int x = 0; x < width; ++x)
                    {
                        int const byteIndex = x / 8;
                        int const bitIndex = 7 - (x % 8);
                        uint8 bit = (source[y * stride + byteIndex] >> bitIndex) & 1;
                        destination[y * width + x] = bit;
                    }
                }
            }
            else if (bitsPerPixel == 2 && planeCount == 1)
            {
                for (int y = 0; y < height; ++y)
                {
                    for (int x = 0; x < width; ++x)
                    {
                        int const byteIndex = x / 4;
                        int const shift = 6 - ((x % 4) * 2);
                        uint8 pixel = (source[y * stride + byteIndex] >> shift) & 0x03;
                        destination[y * width + x] = pixel;
                    }
                }
            }
            else if (bitsPerPixel == 4 && planeCount == 1)
            {
                for (int y = 0; y < height; ++y)
                {
                    for (int x = 0; x < width; ++x)
                    {
                        int const byteIndex = x / 2;
                        int const shift = (1 - (x % 2)) * 4;
                        uint8 pixel = (source[y * stride + byteIndex] >> shift) & 0x0F;
                        destination[y * width + x] = pixel;
                    }
                }
            }
            else if (bitsPerPixel == 4 && planeCount == 4)
            {
                int const planeSize = stride * height;

                for (int y = 0; y < height; ++y)
                {
                    for (int x = 0; x < width; ++x)
                    {
                        int const byteIndex = x / 8;
                        int const bitIndex = 7 - (x % 8);

                        uint8 pixel = 0;
                        for (int plane = 0; plane < planeCount; ++plane)
                        {
                            uint8 bit = (source[plane * planeSize + y * stride + byteIndex] >> bitIndex) & 1;
                            pixel |= (bit << plane);
                        }

                        destination[y * width + x] = pixel;
                    }
                }
            }
            else if (bitsPerPixel == 8)
            {
                std::memcpy(destination, source, static_cast<usize>(width * height));
            }
        }

        void buildEgaPalette(uint8 const* source, Data::Palette& palette, int colorCount)
        {
            palette.format = Data::PaletteFormat::RGBA8;
            palette.colorCount = static_cast<usize>(colorCount);
            palette.data.resize(static_cast<usize>(colorCount * 4));

            for (int i = 0; i < colorCount; ++i)
            {
                if (i * 3 + 2 < 48)
                {
                    palette.data[static_cast<usize>(i * 4 + 0)] = source[i * 3 + 0];
                    palette.data[static_cast<usize>(i * 4 + 1)] = source[i * 3 + 1];
                    palette.data[static_cast<usize>(i * 4 + 2)] = source[i * 3 + 2];
                    palette.data[static_cast<usize>(i * 4 + 3)] = 255;
                }
                else
                {
                    palette.data[static_cast<usize>(i * 4 + 0)] = 0;
                    palette.data[static_cast<usize>(i * 4 + 1)] = 0;
                    palette.data[static_cast<usize>(i * 4 + 2)] = 0;
                    palette.data[static_cast<usize>(i * 4 + 3)] = 255;
                }
            }
        }


    }

    ErrorResult<Data::DecoderError> PcxImageDecoder::decode()
    {
        if (image != nullptr)
        {
            return makeSuccess<Data::DecoderError>();
        }

        auto stream = getSource().stream;

        int64 const length = stream->getLength();
        if (length < static_cast<int64>(HeaderSize))
        {
            return Data::DecoderError::InvalidData;
        }

        Vector<uint8> data;
        data.resize(static_cast<usize>(length));
        usize const readBytes = stream->read(data.asMutablePointer(), data.getCount());

        if (readBytes != data.getCount())
        {
            return Data::DecoderError::IoError;
        }

        if (!hasPcxSignature(data.asPointer(), data.getCount()))
        {
            return Data::DecoderError::UnsupportedFormat;
        }

        Header header{};
        std::memcpy(&header, data.asPointer(), sizeof(Header));

        int const width = getWidth(header);
        int const height = getHeight(header);
        int const bitsPerPixel = getBitsPerPixel(header);

        if (width <= 0 || height <= 0 || width > 65536 || height > 65536)
        {
            return Data::DecoderError::InvalidData;
        }

        int const stride = static_cast<int>(header.bytesPerPlaneLine);
        int const planeCount = static_cast<int>(header.numPlanes);
        usize const decompressedSize = static_cast<usize>(stride * height * planeCount);

        Vector<uint8> decompressed;
        decompressed.resize(decompressedSize);

        if (header.encoding == static_cast<uint8>(Encoding::RleCompression))
        {
            if (!decompressPcxRle(data.asPointer() + HeaderSize, data.getCount() - HeaderSize, decompressed.asMutablePointer(), decompressedSize))
            {
                return Data::DecoderError::InvalidData;
            }
        }
        else
        {
            usize const pixelDataSize = std::min(decompressedSize, data.getCount() - HeaderSize);
            std::memcpy(decompressed.asMutablePointer(), data.asPointer() + HeaderSize, pixelDataSize);
        }

        image = makeUnique<Data::Image>();

        Data::ImageFrame frame;
        frame.image.width = width;
        frame.image.height = height;
        frame.image.stride = width;

        if (bitsPerPixel == 24)
        {
            frame.image.format = Data::PixelFormat::RGB8;
            frame.image.channels = 3;
            frame.image.bitDepth = 8;

            imageBuffer.resize(static_cast<usize>(width * height * 3));
            convertPlanarToRgb8(decompressed.asPointer(), imageBuffer.asMutablePointer(), width, height, stride, planeCount);
        }
        else
        {
            frame.image.format = Data::PixelFormat::Indexed8;
            frame.image.channels = 1;
            frame.image.bitDepth = 8;

            imageBuffer.resize(static_cast<usize>(width * height));
            convertPlanarToPacked(decompressed.asPointer(), imageBuffer.asMutablePointer(), width, height, stride, static_cast<int>(header.bitsPerPlane), planeCount);

            if (bitsPerPixel == 8 && data.getCount() >= VgaPaletteSize + 1)
            {
                usize const paletteOffset = data.getCount() - VgaPaletteSize - 1;
                if (data[paletteOffset] == PaletteMagic)
                {
                    frame.image.palette = Data::Palette::fromRgb8(data.asPointer() + paletteOffset + 1, 256);
                }
                else
                {
                    frame.image.palette = Data::StandardPalettes::ega16();
                }
            }
            else if (bitsPerPixel <= 8)
            {
                int const numColors = 1 << bitsPerPixel;

                if (header.version == static_cast<uint8>(Version::Version25) ||
                    header.version == static_cast<uint8>(Version::Version28WithoutPalette))
                {
                    frame.image.palette = Data::StandardPalettes::ega16();
                }
                else
                {
                    frame.image.palette = Data::Palette{};
                    buildEgaPalette(header.egaPalette, frame.image.palette.getValue(), numColors);
                }
            }
        }

        image->frames.append(frame);
        return makeSuccess<Data::DecoderError>();
    }

    Result<Data::FrameBuffer, Data::DecoderError> PcxImageDecoder::getFrameBuffer(int frameIndex) const
    {
        if (image == nullptr || frameIndex != 0)
        {
            return Data::DecoderError::InvalidData;
        }

        auto const& imagebuffer = image->frames.front().image;

        Data::FrameBuffer frameBuffer;
        frameBuffer.width = imagebuffer.width;
        frameBuffer.height = imagebuffer.height;
        frameBuffer.stride = imagebuffer.stride;
        frameBuffer.format = imagebuffer.format;
        frameBuffer.data = imageBuffer.asPointer();

        return Result<Data::FrameBuffer, Data::DecoderError>::success(frameBuffer);
    }
}
