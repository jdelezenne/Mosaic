#include "PcxImageEncoder.hpp"
#include "PcxFormat.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Data/ImageDecoder.hpp"
#include "Mosaic/Graphics/ImageConversions.hpp"
#include "Mosaic/Storage/Stream.hpp"

#include <cstring>

namespace Mosaic::Pcx
{
    namespace
    {
        bool encodePcxRle(uint8 const* source, usize sourceSize, Vector<uint8>& destination)
        {
            destination.resize(0);
            destination.reserve(sourceSize + sourceSize / 4);

            usize sourcePos = 0;
            while (sourcePos < sourceSize)
            {
                uint8 const value = source[sourcePos];
                usize runLength = 1;

                while (sourcePos + runLength < sourceSize && source[sourcePos + runLength] == value && runLength < 63)
                {
                    ++runLength;
                }

                if (runLength > 1 || (value & 0xC0) == 0xC0)
                {
                    destination.append(static_cast<uint8>(0xC0 | runLength));
                    destination.append(value);
                }
                else
                {
                    destination.append(value);
                }

                sourcePos += runLength;
            }

            return true;
        }

        void convertRgb8ToPlanar(uint8 const* rgb, Vector<uint8>& planar, int width, int height, int stride)
        {
            int const planeSize = stride * height;
            planar.resize(static_cast<usize>(planeSize * 3));

            for (int y = 0; y < height; ++y)
            {
                for (int x = 0; x < width; ++x)
                {
                    int const sourceIndex = (y * width + x) * 3;
                    uint8 const r = rgb[sourceIndex + 0];
                    uint8 const g = rgb[sourceIndex + 1];
                    uint8 const b = rgb[sourceIndex + 2];

                    planar[0 * planeSize + y * stride + x] = r;
                    planar[1 * planeSize + y * stride + x] = g;
                    planar[2 * planeSize + y * stride + x] = b;
                }

                for (int x = width; x < stride; ++x)
                {
                    planar[0 * planeSize + y * stride + x] = 0;
                    planar[1 * planeSize + y * stride + x] = 0;
                    planar[2 * planeSize + y * stride + x] = 0;
                }
            }
        }

        void convertIndexed8ToPacked(uint8 const* indexed, Vector<uint8>& packed, int width, int height, int stride)
        {
            int const planeSize = stride * height;
            packed.resize(static_cast<usize>(planeSize));

            for (int y = 0; y < height; ++y)
            {
                for (int x = 0; x < width; ++x)
                {
                    packed[y * stride + x] = indexed[y * width + x];
                }

                for (int x = width; x < stride; ++x)
                {
                    packed[y * stride + x] = 0;
                }
            }
        }
    }

    ErrorResult<Data::EncoderError> PcxImageEncoder::encode()
    {
        auto const& context = getEncodingContext();
        Stream* const outputStream = context.stream;

        if (context.decoder == nullptr || outputStream == nullptr || !outputStream->canWrite())
        {
            return Data::EncoderError::InvalidInput;
        }

        auto decoder = dynamic_cast<ImageDecoder const*>(context.decoder);
        if (decoder == nullptr)
        {
            return Data::EncoderError::NotSupported;
        }

        auto* image = decoder->getImage();
        if (image == nullptr || image->frames.isEmpty())
        {
            return Data::EncoderError::InvalidInput;
        }

        int selectedFrame = Data::getEncodingOption<int>(context.options, "image.frameIndex", 0);
        if (selectedFrame < 0 || selectedFrame >= decoder->getFrameCount())
        {
            return Data::EncoderError::InvalidOption;
        }

        auto bufferResult = decoder->getFrameBuffer(selectedFrame);
        if (bufferResult.isError())
        {
            return Data::EncoderError::InvalidInput;
        }

        auto const buffer = bufferResult.getValue();
        auto const& frame = image->frames[selectedFrame];

        int const width = buffer.width;
        int const height = buffer.height;

        if (width <= 0 || height <= 0 || width > 65535 || height > 65535)
        {
            return Data::EncoderError::InvalidInput;
        }

        bool const useRle = Data::getEncodingOption<bool>(context.options, "pcx.useRle", true);

        Header header{};
        header.manufacturer = PcxSignature;
        header.version = static_cast<uint8>(Version::Version30);
        header.encoding = useRle ? static_cast<uint8>(Encoding::RleCompression) : static_cast<uint8>(Encoding::None);
        header.xMin = 0;
        header.yMin = 0;
        header.xMax = static_cast<uint16>(width - 1);
        header.yMax = static_cast<uint16>(height - 1);
        header.hDpi = 72;
        header.vDpi = 72;
        header.reserved1 = 0;
        std::memset(header.reserved2, 0, sizeof(header.reserved2));
        std::memset(header.egaPalette, 0, sizeof(header.egaPalette));

        Vector<uint8> sourceData;
        uint8 const* sourcePixels = buffer.data;
        bool needsPalette = false;

        switch (buffer.format)
        {
        case Data::PixelFormat::RGB8:
            header.bitsPerPlane = 8;
            header.numPlanes = 3;
            header.paletteInfo = static_cast<uint16>(PaletteInfo::ColorOrBw);
            break;

        case Data::PixelFormat::Indexed8:
            if (!frame.image.palette.hasValue() || frame.image.palette.getValue().isEmpty())
            {
                return Data::EncoderError::InvalidInput;
            }
            header.bitsPerPlane = 8;
            header.numPlanes = 1;
            header.paletteInfo = static_cast<uint16>(PaletteInfo::ColorOrBw);
            needsPalette = true;
            break;

        case Data::PixelFormat::RGBA8:
        case Data::PixelFormat::BGR8:
        case Data::PixelFormat::BGRA8:
            sourceData = Graphics::ImageConversions::convertPixelFormat(
                sourcePixels,
                buffer.stride,
                width,
                height,
                buffer.format,
                Data::PixelFormat::RGB8);
            sourcePixels = sourceData.asPointer();
            header.bitsPerPlane = 8;
            header.numPlanes = 3;
            header.paletteInfo = static_cast<uint16>(PaletteInfo::ColorOrBw);
            break;

        case Data::PixelFormat::Gray8:
        default:
            header.bitsPerPlane = 8;
            header.numPlanes = 1;
            header.paletteInfo = static_cast<uint16>(PaletteInfo::Grayscale);
            break;
        }

        int const stride = ((width * header.bitsPerPlane + 7) / 8 + 1) & ~1;
        header.bytesPerPlaneLine = static_cast<uint16>(stride);

        outputStream->write(&header, sizeof(Header));

        Vector<uint8> planarData;
        if (header.numPlanes == 3)
        {
            convertRgb8ToPlanar(sourcePixels, planarData, width, height, stride);
        }
        else
        {
            convertIndexed8ToPacked(sourcePixels, planarData, width, height, stride);
        }

        if (useRle)
        {
            Vector<uint8> compressed;
            if (!encodePcxRle(planarData.asPointer(), planarData.getCount(), compressed))
            {
                return Data::EncoderError::IoError;
            }
            outputStream->write(compressed.asPointer(), compressed.getCount());
        }
        else
        {
            outputStream->write(planarData.asPointer(), planarData.getCount());
        }

        if (needsPalette)
        {
            uint8 const paletteMagic = static_cast<uint8>(PaletteMagic);
            outputStream->write(&paletteMagic, 1);

            Vector<uint8> vgaPalette;
            vgaPalette.resize(VgaPaletteSize);
            
            usize const paletteColors = frame.image.palette.hasValue() ? std::min<usize>(256, frame.image.palette.getValue().getCount() / 4) : 0;
            for (usize i = 0; i < paletteColors; ++i)
            {
                Data::Palette const& pal = frame.image.palette.getValue();
                vgaPalette[i * 3 + 0] = pal[i * 4 + 0];
                vgaPalette[i * 3 + 1] = pal[i * 4 + 1];
                vgaPalette[i * 3 + 2] = pal[i * 4 + 2];
            }

            for (usize i = paletteColors * 3; i < VgaPaletteSize; ++i)
            {
                vgaPalette[i] = 0;
            }

            outputStream->write(vgaPalette.asPointer(), VgaPaletteSize);
        }

        return makeSuccess<Data::EncoderError>();
    }
}

