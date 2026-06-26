#include "PnmImageDecoder.hpp"
#include "PnmFormat.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"

#include <cctype>

namespace Mosaic::Pnm
{
    namespace
    {
        bool isWhitespace(int c)
        {
            return (c == ' ' || c == '\t' || c == '\r' || c == '\n');
        }

        bool skipWhitespaceAndComments(Data::DataSource& source)
        {
            while (true)
            {
                int64 const pos = source.stream->getPosition();
                uint8 c = 0;
                usize const readCount = source.stream->read(&c, 1);

                if (readCount == 0)
                {
                    return false;
                }

                if (c == '#')
                {
                    while (true)
                    {
                        usize const commentReadCount = source.stream->read(&c, 1);
                        if (commentReadCount == 0 || c == '\n')
                        {
                            break;
                        }
                    }
                    continue;
                }

                if (isWhitespace(static_cast<int>(c)))
                {
                    continue;
                }

                source.stream->seek(pos, StreamSeekOrigin::Begin);
                return true;
            }
        }

        Optional<int> readAsciiInteger(Data::DataSource& source)
        {
            if (!skipWhitespaceAndComments(source))
            {
                return nilOption;
            }

            Vector<uint8> buffer;
            buffer.reserve(32);

            while (true)
            {
                uint8 c = 0;
                usize const readCount = source.stream->read(&c, 1);

                if (readCount == 0)
                {
                    break;
                }

                if (std::isdigit(static_cast<int>(c)) != 0)
                {
                    buffer.append(c);
                }
                else
                {
                    source.stream->seek(source.stream->getPosition() - 1, StreamSeekOrigin::Begin);
                    break;
                }
            }

            if (buffer.isEmpty())
            {
                return nilOption;
            }

            int value = 0;
            for (uint8 const digit : buffer)
            {
                value = value * 10 + (digit - '0');
            }

            return value;
        }

        bool readPbmAscii(Data::DataSource& source, uint8* destination, int width, int height)
        {
            for (int y = 0; y < height; ++y)
            {
                for (int x = 0; x < width; ++x)
                {
                    Optional<int> const pixel = readAsciiInteger(source);
                    if (!pixel.hasValue())
                    {
                        return false;
                    }

                    destination[y * width + x] = (pixel.getValue() != 0) ? 0 : 255;
                }
            }

            return true;
        }

        bool readPgmAscii(Data::DataSource& source, uint8* destination, int width, int height, int maxValue)
        {
            float const scale = (maxValue != 0) ? (255.0f / static_cast<float>(maxValue)) : 1.0f;

            for (int y = 0; y < height; ++y)
            {
                for (int x = 0; x < width; ++x)
                {
                    Optional<int> const pixel = readAsciiInteger(source);
                    if (!pixel.hasValue())
                    {
                        return false;
                    }

                    int const scaled = static_cast<int>(static_cast<float>(pixel.getValue()) * scale);
                    destination[y * width + x] = static_cast<uint8>(scaled);
                }
            }

            return true;
        }

        bool readPpmAscii(Data::DataSource& source, uint8* destination, int width, int height, int maxValue)
        {
            float const scale = (maxValue != 0) ? (255.0f / static_cast<float>(maxValue)) : 1.0f;

            for (int y = 0; y < height; ++y)
            {
                for (int x = 0; x < width; ++x)
                {
                    for (int c = 0; c < 3; ++c)
                    {
                        Optional<int> const pixel = readAsciiInteger(source);
                        if (!pixel.hasValue())
                        {
                            return false;
                        }

                        int const scaled = static_cast<int>(static_cast<float>(pixel.getValue()) * scale);
                        destination[(y * width + x) * 3 + c] = static_cast<uint8>(scaled);
                    }
                }
            }

            return true;
        }

        bool readPbmBinary(Data::DataSource& source, uint8* destination, int width, int height)
        {
            int const bytesPerRow = (width + 7) / 8;
            Vector<uint8> rowBuffer;
            rowBuffer.resize(static_cast<usize>(bytesPerRow));

            for (int y = 0; y < height; ++y)
            {
                usize const readCount = source.stream->read(rowBuffer.asMutablePointer(), rowBuffer.getCount());
                if (readCount != rowBuffer.getCount())
                {
                    return false;
                }

                for (int x = 0; x < width; ++x)
                {
                    int const byteIndex = x / 8;
                    int const bitIndex = 7 - (x % 8);
                    uint8 const bit = (rowBuffer[static_cast<usize>(byteIndex)] >> bitIndex) & 1;
                    destination[y * width + x] = (bit != 0) ? 0 : 255;
                }
            }

            return true;
        }

        bool readPgmBinary(Data::DataSource& source, uint8* destination, int width, int height, int maxValue)
        {
            bool const is16Bit = (maxValue > 255);
            usize const pixelCount = static_cast<usize>(width * height);
            float const scale = (maxValue != 0) ? (255.0f / static_cast<float>(maxValue)) : 1.0f;

            if (is16Bit)
            {
                Vector<uint16> buffer;
                buffer.resize(pixelCount);
                usize const readCount = source.stream->read(reinterpret_cast<uint8*>(buffer.asMutablePointer()), pixelCount * 2);
                if (readCount != pixelCount * 2)
                {
                    return false;
                }

                for (usize i = 0; i < pixelCount; ++i)
                {
                    uint16 const value = (buffer[i] >> 8) | ((buffer[i] & 0xFF) << 8);
                    int const scaled = static_cast<int>(static_cast<float>(value) * scale);
                    destination[i] = static_cast<uint8>(scaled);
                }
            }
            else
            {
                usize const readCount = source.stream->read(destination, pixelCount);
                if (readCount != pixelCount)
                {
                    return false;
                }

                if (maxValue != 255)
                {
                    for (usize i = 0; i < pixelCount; ++i)
                    {
                        int const scaled = static_cast<int>(static_cast<float>(destination[i]) * scale);
                        destination[i] = static_cast<uint8>(scaled);
                    }
                }
            }

            return true;
        }

        bool readPpmBinary(Data::DataSource& source, uint8* destination, int width, int height, int maxValue)
        {
            bool const is16Bit = (maxValue > 255);
            usize const pixelCount = static_cast<usize>(width * height * 3);
            float const scale = (maxValue != 0) ? (255.0f / static_cast<float>(maxValue)) : 1.0f;

            if (is16Bit)
            {
                Vector<uint16> buffer;
                buffer.resize(pixelCount);
                usize const readCount = source.stream->read(reinterpret_cast<uint8*>(buffer.asMutablePointer()), pixelCount * 2);
                if (readCount != pixelCount * 2)
                {
                    return false;
                }

                for (usize i = 0; i < pixelCount; ++i)
                {
                    uint16 const value = (buffer[i] >> 8) | ((buffer[i] & 0xFF) << 8);
                    int const scaled = static_cast<int>(static_cast<float>(value) * scale);
                    destination[i] = static_cast<uint8>(scaled);
                }
            }
            else
            {
                usize const readCount = source.stream->read(destination, pixelCount);
                if (readCount != pixelCount)
                {
                    return false;
                }

                if (maxValue != 255)
                {
                    for (usize i = 0; i < pixelCount; ++i)
                    {
                        int const scaled = static_cast<int>(static_cast<float>(destination[i]) * scale);
                        destination[i] = static_cast<uint8>(scaled);
                    }
                }
            }

            return true;
        }
    }

    ErrorResult<Data::DecoderError> PnmImageDecoder::decode()
    {
        if (image != nullptr)
        {
            return makeSuccess<Data::DecoderError>();
        }

        auto& source = getSource();
        source.stream->seek(0, StreamSeekOrigin::Begin);

        uint8 header[2]{};
        usize readCount = source.stream->read(header, 2);
        if (readCount != 2 || !isPnmSignature(header, 2))
        {
            return Data::DecoderError::UnsupportedFormat;
        }

        uint8 const magic = header[1];
        FormatType const format = getFormatType(magic);
        bool const isBinary = isBinaryFormat(magic);

        if (format == FormatType::Unknown || format == FormatType::Pam)
        {
            return Data::DecoderError::UnsupportedFormat;
        }

        Optional<int> const widthOpt = readAsciiInteger(source);
        if (!widthOpt.hasValue())
        {
            return Data::DecoderError::InvalidData;
        }

        Optional<int> const heightOpt = readAsciiInteger(source);
        if (!heightOpt.hasValue())
        {
            return Data::DecoderError::InvalidData;
        }

        int const width = widthOpt.getValue();
        int const height = heightOpt.getValue();

        if (width <= 0 || height <= 0 || width > 65536 || height > 65536)
        {
            return Data::DecoderError::InvalidData;
        }

        int maxValue = 1;
        if (format != FormatType::Pbm)
        {
            Optional<int> const maxValueOpt = readAsciiInteger(source);
            if (!maxValueOpt.hasValue())
            {
                return Data::DecoderError::InvalidData;
            }

            maxValue = maxValueOpt.getValue();
            if (maxValue <= 0 || maxValue > 65535)
            {
                return Data::DecoderError::InvalidData;
            }
        }

        uint8 whitespace = 0;
        readCount = source.stream->read(&whitespace, 1);
        if (readCount != 1 || !isWhitespace(static_cast<int>(whitespace)))
        {
            return Data::DecoderError::InvalidData;
        }

        image = makeUnique<Data::Image>();
        Data::ImageFrame frame;
        frame.image.width = width;
        frame.image.height = height;

        bool success = false;

        switch (format)
        {
            case FormatType::Pbm:
            {
                frame.image.format = Data::PixelFormat::Gray8;
                frame.image.channels = 1;
                frame.image.bitDepth = 8;
                frame.image.stride = width;

                imageBuffer.resize(static_cast<usize>(width * height));

                if (isBinary)
                {
                    success = readPbmBinary(source, imageBuffer.asMutablePointer(), width, height);
                }
                else
                {
                    success = readPbmAscii(source, imageBuffer.asMutablePointer(), width, height);
                }
                break;
            }

            case FormatType::Pgm:
            {
                frame.image.format = Data::PixelFormat::Gray8;
                frame.image.channels = 1;
                frame.image.bitDepth = 8;
                frame.image.stride = width;

                imageBuffer.resize(static_cast<usize>(width * height));

                if (isBinary)
                {
                    success = readPgmBinary(source, imageBuffer.asMutablePointer(), width, height, maxValue);
                }
                else
                {
                    success = readPgmAscii(source, imageBuffer.asMutablePointer(), width, height, maxValue);
                }
                break;
            }

            case FormatType::Ppm:
            {
                frame.image.format = Data::PixelFormat::RGB8;
                frame.image.channels = 3;
                frame.image.bitDepth = 8;
                frame.image.stride = width * 3;

                imageBuffer.resize(static_cast<usize>(width * height * 3));

                if (isBinary)
                {
                    success = readPpmBinary(source, imageBuffer.asMutablePointer(), width, height, maxValue);
                }
                else
                {
                    success = readPpmAscii(source, imageBuffer.asMutablePointer(), width, height, maxValue);
                }
                break;
            }

            default:
                return Data::DecoderError::UnsupportedFormat;
        }

        if (!success)
        {
            return Data::DecoderError::InvalidData;
        }

        image->frames.append(frame);
        return makeSuccess<Data::DecoderError>();
    }

    Result<Data::FrameBuffer, Data::DecoderError> PnmImageDecoder::getFrameBuffer(int frameIndex) const
    {
        if (image == nullptr || frameIndex != 0)
        {
            return Data::DecoderError::InvalidData;
        }

        auto const& imageFrame = image->frames.front().image;

        Data::FrameBuffer frameBuffer;
        frameBuffer.width = imageFrame.width;
        frameBuffer.height = imageFrame.height;
        frameBuffer.stride = imageFrame.stride;
        frameBuffer.format = imageFrame.format;
        frameBuffer.data = imageBuffer.asPointer();

        return Result<Data::FrameBuffer, Data::DecoderError>::success(frameBuffer);
    }
}

