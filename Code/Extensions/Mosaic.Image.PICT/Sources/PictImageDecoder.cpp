#include "PictImageDecoder.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Core/Logging.hpp"

#include <cstring>

namespace Mosaic::Pict
{
    namespace
    {
        constexpr uint16 maxUInt16(uint16 a, uint16 b)
        {
            return (a > b) ? a : b;
        }

        template<typename T>
        void writeUInt16(T* ptr, uint16 value)
        {
            uint8* bytes = reinterpret_cast<uint8*>(ptr);
            bytes[0] = static_cast<uint8>((value >> 8) & 0xFF);
            bytes[1] = static_cast<uint8>(value & 0xFF);
        }

        template<typename T>
        uint16 readUInt16(T const* ptr)
        {
            uint8 const* bytes = reinterpret_cast<uint8 const*>(ptr);
            return static_cast<uint16>((bytes[0] << 8) | bytes[1]);
        }
    }

    void PictImageDecoder::setupOpcodesCommon()
    {
        opcodes.pushBack({0x0000, &PictImageDecoder::opcodeNop, "NOP"});
        opcodes.pushBack({0x0001, &PictImageDecoder::opcodeClip, "Clip"});
        opcodes.pushBack({0x0003, &PictImageDecoder::opcodeTxFont, "TxFont"});
        opcodes.pushBack({0x0004, &PictImageDecoder::opcodeTxFace, "TxFace"});
        opcodes.pushBack({0x0007, &PictImageDecoder::opcodePnSize, "PnSize"});
        opcodes.pushBack({0x0009, &PictImageDecoder::opcodePnPat, "PnPat"});
        opcodes.pushBack({0x000D, &PictImageDecoder::opcodeTxSize, "TxSize"});
        opcodes.pushBack({0x0010, &PictImageDecoder::opcodeTxRatio, "TxRatio"});
        opcodes.pushBack({0x0011, &PictImageDecoder::opcodeVersionOp, "VersionOp"});
        opcodes.pushBack({0x001E, &PictImageDecoder::opcodeNop, "DefHilite"});
        opcodes.pushBack({0x0022, &PictImageDecoder::opcodeShortLine, "ShortLine"});
        opcodes.pushBack({0x0023, &PictImageDecoder::opcodeShortLineFrom, "ShortLineFrom"});
        opcodes.pushBack({0x0028, &PictImageDecoder::opcodeLongText, "LongText"});
        opcodes.pushBack({0x0091, &PictImageDecoder::opcodeBitsRgn, "BitsRgn"});
        opcodes.pushBack({0x0099, &PictImageDecoder::opcodePackBitsRgn, "PackBitsRgn"});
        opcodes.pushBack({0x00A0, &PictImageDecoder::opcodeShortComment, "ShortComment"});
        opcodes.pushBack({0x00A1, &PictImageDecoder::opcodeLongComment, "LongComment"});
        opcodes.pushBack({0x00FF, &PictImageDecoder::opcodeOpEndPic, "OpEndPic"});
        opcodes.pushBack({0x0C00, &PictImageDecoder::opcodeHeaderOp, "HeaderOp"});
        opcodes.pushBack({0x1101, &PictImageDecoder::opcodeVersionOp1, "VersionOp1"});
    }

    void PictImageDecoder::setupOpcodesNormal()
    {
        setupOpcodesCommon();
        opcodes.pushBack({0x0090, &PictImageDecoder::opcodeBitsRect, "BitsRect"});
        opcodes.pushBack({0x0098, &PictImageDecoder::opcodePackBitsRect, "PackBitsRect"});
        opcodes.pushBack({0x009A, &PictImageDecoder::opcodeDirectBitsRect, "DirectBitsRect"});
    }

    void PictImageDecoder::opcodeNop(ByteStream&)
    {
    }

    void PictImageDecoder::opcodeClip(ByteStream& stream)
    {
        int const size = stream.readUInt16BE();
        if (size >= 10)
        {
            stream.skip(size - 2);
        }
    }

    void PictImageDecoder::opcodeTxFont(ByteStream& stream)
    {
        stream.readUInt16BE();
    }

    void PictImageDecoder::opcodeTxFace(ByteStream& stream)
    {
        stream.readUInt8();
    }

    void PictImageDecoder::opcodePnSize(ByteStream& stream)
    {
        stream.readUInt16BE();
        stream.readUInt16BE();
    }

    void PictImageDecoder::opcodePnPat(ByteStream& stream)
    {
        for (int i = 0; i < 8; ++i)
        {
            penPattern[i] = stream.readUInt8();
        }
    }

    void PictImageDecoder::opcodeTxSize(ByteStream& stream)
    {
        stream.readUInt16BE();
    }

    void PictImageDecoder::opcodeTxRatio(ByteStream& stream)
    {
        stream.readUInt16BE();
        stream.readUInt16BE();
        stream.readUInt16BE();
        stream.readUInt16BE();
    }

    void PictImageDecoder::opcodeVersionOp(ByteStream& stream)
    {
        uint16 const versionCode = stream.readUInt16BE();
        if (versionCode != 0x02FF)
        {
            MOSAIC_LOG_ERROR("PICT", "Unknown PICT version: 0x{:04X}", versionCode);
            continueParsing = false;
        }
        else
        {
            version = 2;
        }
    }

    void PictImageDecoder::opcodeVersionOp1(ByteStream&)
    {
        version = 1;
    }

    void PictImageDecoder::opcodeShortLine(ByteStream& stream)
    {
        stream.skip(6);
    }

    void PictImageDecoder::opcodeShortLineFrom(ByteStream& stream)
    {
        stream.skip(2);
    }

    void PictImageDecoder::opcodeLongText(ByteStream& stream)
    {
        stream.readUInt16BE();
        stream.readUInt16BE();
        stream.skip(stream.readUInt8());
    }

    void PictImageDecoder::opcodeBitsRgn(ByteStream& stream)
    {
        unpackBitsRectOrRgn(stream, false, true);
    }

    void PictImageDecoder::opcodePackBitsRgn(ByteStream& stream)
    {
        unpackBitsRectOrRgn(stream, true, true);
    }

    void PictImageDecoder::opcodeShortComment(ByteStream& stream)
    {
        stream.readUInt16BE();
    }

    void PictImageDecoder::opcodeLongComment(ByteStream& stream)
    {
        stream.readUInt16BE();
        uint16 const size = stream.readUInt16BE();
        stream.skip(size);
    }

    void PictImageDecoder::opcodeOpEndPic(ByteStream&)
    {
        continueParsing = false;
    }

    void PictImageDecoder::opcodeHeaderOp(ByteStream& stream)
    {
        stream.readUInt16BE();
        stream.readUInt16BE();
        stream.readUInt32BE();
        stream.readUInt32BE();
        
        Rect origResRect;
        origResRect.top = stream.readInt16BE();
        origResRect.left = stream.readInt16BE();
        origResRect.bottom = stream.readInt16BE();
        origResRect.right = stream.readInt16BE();
        
        stream.readUInt32BE();
    }

    void PictImageDecoder::opcodeBitsRect(ByteStream& stream)
    {
        unpackBitsRectOrRgn(stream, false, false);
    }

    void PictImageDecoder::opcodePackBitsRect(ByteStream& stream)
    {
        unpackBitsRectOrRgn(stream, true, false);
    }

    void PictImageDecoder::opcodeDirectBitsRect(ByteStream& stream)
    {
        PixMap pixMap = readRowBytes(stream, true);
        pixMap.rowBytes = pixMap.rowBytes & 0x7FFF;
        unpackBitsRect(stream, false, pixMap);
    }

    void PictImageDecoder::unpackBitsRectOrRgn(ByteStream& stream, bool compressed, bool hasRegion)
    {
        PixMap pixMap = readRowBytes(stream, false);
        bool const hasPixMap = (pixMap.rowBytes & 0x8000) != 0;
        pixMap.rowBytes = pixMap.rowBytes & 0x7FFF;

        if (hasPixMap)
        {
            unpackBitsRect(stream, true, pixMap);
        }
        else
        {
            unpackBits(stream, compressed, hasRegion);
        }
    }

    PixMap PictImageDecoder::readPixMap(ByteStream& stream, bool hasBaseAddr, bool hasRowBytes)
    {
        PixMap pixMap;

        if (hasRowBytes)
        {
            pixMap.baseAddr = hasBaseAddr ? stream.readUInt32BE() : 0;
            uint16 const rowBytes = stream.readUInt16BE();
            pixMap.rowBytes = rowBytes & 0x7FFF;
        }

        pixMap.bounds.top = stream.readInt16BE();
        pixMap.bounds.left = stream.readInt16BE();
        pixMap.bounds.bottom = stream.readInt16BE();
        pixMap.bounds.right = stream.readInt16BE();
        pixMap.pmVersion = stream.readUInt16BE();
        pixMap.packType = stream.readUInt16BE();
        pixMap.packSize = stream.readUInt32BE();
        pixMap.hRes = stream.readUInt32BE();
        pixMap.vRes = stream.readUInt32BE();
        pixMap.pixelType = stream.readUInt16BE();
        pixMap.pixelSize = stream.readUInt16BE();
        pixMap.cmpCount = stream.readUInt16BE();
        pixMap.cmpSize = stream.readUInt16BE();
        pixMap.planeBytes = stream.readUInt32BE();
        pixMap.pmTable = stream.readUInt32BE();
        pixMap.pmReserved = stream.readUInt32BE();

        return pixMap;
    }

    PixMap PictImageDecoder::readRowBytes(ByteStream& stream, bool hasBaseAddr)
    {
        PixMap pixMap;
        pixMap.baseAddr = hasBaseAddr ? stream.readUInt32BE() : 0;
        pixMap.rowBytes = stream.readUInt16BE();
        return pixMap;
    }

    void PictImageDecoder::unpackBitsRect(ByteStream& stream, bool withPalette, PixMap pixMap)
    {
        PixMap fullPixMap = readPixMap(stream, !withPalette, false);
        fullPixMap.baseAddr = pixMap.baseAddr;
        fullPixMap.rowBytes = pixMap.rowBytes;

        if (withPalette)
        {
            stream.readUInt32BE();
            stream.readUInt16BE();
            uint16 const paletteColorCount = stream.readUInt16BE() + 1;

            palette.format = Data::PaletteFormat::RGBA8;
            palette.colorCount = paletteColorCount;
            palette.data.resize(static_cast<usize>(paletteColorCount) * 4);

            for (uint16 i = 0; i < paletteColorCount; ++i)
            {
                stream.readUInt16BE();
                uint8 const r = stream.readUInt16BE() >> 8;
                uint8 const g = stream.readUInt16BE() >> 8;
                uint8 const b = stream.readUInt16BE() >> 8;
                palette.data[i * 4 + 0] = r;
                palette.data[i * 4 + 1] = g;
                palette.data[i * 4 + 2] = b;
                palette.data[i * 4 + 3] = 255;
            }
        }

        Rect srcRect;
        srcRect.top = stream.readInt16BE();
        srcRect.left = stream.readInt16BE();
        srcRect.bottom = stream.readInt16BE();
        srcRect.right = stream.readInt16BE();

        Rect dstRect;
        dstRect.top = stream.readInt16BE();
        dstRect.left = stream.readInt16BE();
        dstRect.bottom = stream.readInt16BE();
        dstRect.right = stream.readInt16BE();

        stream.readUInt16BE();

        uint16 const width = srcRect.width();
        uint16 const height = srcRect.height();

        uint8 bytesPerPixel = 0;
        if (fullPixMap.pixelSize <= 8)
        {
            bytesPerPixel = 1;
        }
        else if (fullPixMap.pixelSize == 32)
        {
            bytesPerPixel = fullPixMap.cmpCount;
        }
        else
        {
            bytesPerPixel = fullPixMap.pixelSize / 8;
        }

        uint32 const lineSize = maxUInt16(static_cast<uint16>(width * bytesPerPixel + (8 * 2 / fullPixMap.pixelSize)), fullPixMap.rowBytes);
        Vector<uint8> buffer;
        buffer.resize(static_cast<usize>(lineSize) * height);
        std::memset(buffer.asMutablePointer(), 0, buffer.getCount());

        for (uint16 i = 0; i < fullPixMap.bounds.height(); ++i)
        {
            if (fullPixMap.packType == 1 || fullPixMap.rowBytes < 8)
            {
                if (bytesPerPixel == 1 && fullPixMap.pixelSize == 8)
                {
                    stream.read(&buffer[i * width], width);
                    if (width < fullPixMap.rowBytes)
                    {
                        stream.skip(fullPixMap.rowBytes - width);
                    }
                }
                else
                {
                    MOSAIC_LOG_ERROR("PICT", "Unsupported unpacked DirectBitsRect data");
                    continueParsing = false;
                    return;
                }
            }
            else if (fullPixMap.packType == 2)
            {
                MOSAIC_LOG_ERROR("PICT", "Unsupported unpacked DirectBitsRect data (no padding)");
                continueParsing = false;
                return;
            }
            else if (fullPixMap.packType == 0 || fullPixMap.packType > 2)
            {
                uint16 const byteCount = (fullPixMap.rowBytes > 250) ? stream.readUInt16BE() : stream.readUInt8();
                
                Vector<uint8> rowData;
                rowData.resize(byteCount);
                stream.read(rowData.asMutablePointer(), byteCount);
                
                ByteStream rowStream(rowData.asPointer(), rowData.getCount());
                unpackBitsLine(buffer.asMutablePointer() + static_cast<usize>(i) * width * bytesPerPixel, fullPixMap.rowBytes, rowStream, fullPixMap.pixelSize, bytesPerPixel);
            }
        }

        int const outWidth = width;
        int const outHeight = height;

        switch (bytesPerPixel)
        {
            case 1:
            {
                outputSurface.resize(static_cast<usize>(outWidth) * outHeight);
                std::memcpy(outputSurface.asMutablePointer(), buffer.asPointer(), outputSurface.getCount());
                surfaceWidth = outWidth;
                surfaceHeight = outHeight;
                surfaceBytesPerPixel = 1;
                break;
            }

            case 2:
            {
                outputSurface.resize(static_cast<usize>(outWidth) * outHeight * 2);
                for (int y = 0; y < outHeight; ++y)
                {
                    for (int x = 0; x < outWidth; ++x)
                    {
                        uint16 const value = readUInt16(buffer.asPointer() + (y * outWidth + x) * 2);
                        writeUInt16(outputSurface.asMutablePointer() + (y * outWidth + x) * 2, value);
                    }
                }
                surfaceWidth = outWidth;
                surfaceHeight = outHeight;
                surfaceBytesPerPixel = 2;
                break;
            }

            case 3:
            {
                outputSurface.resize(static_cast<usize>(outWidth) * outHeight * 3);
                for (uint16 y = 0; y < outHeight; ++y)
                {
                    uint8* dst = outputSurface.asMutablePointer() + y * outWidth * 3;
                    for (uint16 x = 0; x < outWidth; ++x)
                    {
                        *dst++ = buffer[y * outWidth * 3 + outWidth * 0 + x];
                        *dst++ = buffer[y * outWidth * 3 + outWidth * 1 + x];
                        *dst++ = buffer[y * outWidth * 3 + outWidth * 2 + x];
                    }
                }
                surfaceWidth = outWidth;
                surfaceHeight = outHeight;
                surfaceBytesPerPixel = 3;
                break;
            }

            case 4:
            {
                outputSurface.resize(static_cast<usize>(outWidth) * outHeight * 3);
                for (uint16 y = 0; y < outHeight; ++y)
                {
                    uint8* dst = outputSurface.asMutablePointer() + y * outWidth * 3;
                    for (uint16 x = 0; x < outWidth; ++x)
                    {
                        *dst++ = buffer[y * outWidth * 4 + outWidth * 1 + x];
                        *dst++ = buffer[y * outWidth * 4 + outWidth * 2 + x];
                        *dst++ = buffer[y * outWidth * 4 + outWidth * 3 + x];
                    }
                }
                surfaceWidth = outWidth;
                surfaceHeight = outHeight;
                surfaceBytesPerPixel = 3;
                break;
            }

            default:
                MOSAIC_LOG_ERROR("PICT", "Unsupported bytes per pixel: {}", bytesPerPixel);
                continueParsing = false;
                break;
        }
    }

    void PictImageDecoder::unpackBits(ByteStream&, bool, bool)
    {
        MOSAIC_LOG_ERROR("PICT", "unpackBits not fully implemented");
    }

    void PictImageDecoder::unpackBitsLine(uint8* out, uint32 length, ByteStream& data, uint8 bitsPerPixel, uint8 bytesPerPixel)
    {
        uint32 dataDecoded = 0;
        uint8 const bytesPerDecode = (bytesPerPixel == 2) ? 2 : 1;

        while (data.getPosition() < data.getLength() && dataDecoded < length)
        {
            uint8 const op = data.readUInt8();

            if ((op & 0x80) != 0)
            {
                uint32 const runSize = (op ^ 255) + 2;
                uint16 const value = (bytesPerDecode == 2) ? data.readUInt16BE() : data.readUInt8();

                for (uint32 i = 0; i < runSize; ++i)
                {
                    if (bytesPerDecode == 2)
                    {
                        writeUInt16(out, value);
                        out += 2;
                    }
                    else
                    {
                        outputPixelBuffer(out, value, bitsPerPixel);
                    }
                }
                dataDecoded += runSize * bytesPerDecode;
            }
            else
            {
                uint32 const runSize = op + 1;

                if (bytesPerDecode == 1)
                {
                    for (uint32 i = 0; i < runSize; ++i)
                    {
                        outputPixelBuffer(out, data.readUInt8(), bitsPerPixel);
                    }
                }
                else
                {
                    for (uint32 i = 0; i < runSize; ++i)
                    {
                        writeUInt16(out, data.readUInt16BE());
                        out += 2;
                    }
                }

                dataDecoded += runSize * bytesPerDecode;
            }
        }
    }

    void PictImageDecoder::outputPixelBuffer(uint8*& out, uint8 value, uint8 bitsPerPixel)
    {
        switch (bitsPerPixel)
        {
            case 1:
                for (int i = 7; i >= 0; --i)
                {
                    *out++ = (value >> i) & 1;
                }
                break;

            case 2:
                for (int i = 6; i >= 0; i -= 2)
                {
                    *out++ = (value >> i) & 3;
                }
                break;

            case 4:
                *out++ = (value >> 4) & 0xF;
                *out++ = value & 0xF;
                break;

            default:
                *out++ = value;
                break;
        }
    }

    void PictImageDecoder::skipBitsRect(ByteStream& stream, bool withPalette)
    {
        if (!withPalette)
        {
            stream.readUInt32BE();
        }

        uint16 rowBytes = stream.readUInt16BE();
        uint16 height = stream.readUInt16BE();
        stream.readUInt16BE();
        height = stream.readUInt16BE() - height;
        stream.readUInt16BE();

        uint16 packType = 0;

        if ((rowBytes & 0xC000) != 0)
        {
            stream.readUInt16BE();
            packType = stream.readUInt16BE();
            stream.skip(14);
            stream.readUInt16BE();
            stream.skip(16);

            if (withPalette)
            {
                stream.readUInt32BE();
                stream.readUInt16BE();
                stream.skip((stream.readUInt16BE() + 1) * 8);
            }

            rowBytes &= 0x7FFF;
        }

        stream.skip(18);

        for (uint16 i = 0; i < height; ++i)
        {
            if (packType == 1 || packType == 2 || rowBytes < 8)
            {
                MOSAIC_LOG_ERROR("PICT", "Unsupported unpacked PackBitsRect data in skip");
                continueParsing = false;
                return;
            }
            else if (packType == 0 || packType > 2)
            {
                stream.skip((rowBytes > 250) ? stream.readUInt16BE() : stream.readUInt8());
            }
        }
    }

    ErrorResult<Data::DecoderError> PictImageDecoder::decode()
    {
        if (image != nullptr)
        {
            return makeSuccess<Data::DecoderError>();
        }

        auto& source = getSource();
        if (source.stream == nullptr || !source.stream->canRead())
        {
            return Data::DecoderError::InvalidData;
        }

        int64 const length = source.stream->getLength();
        if (length <= 0)
        {
            return Data::DecoderError::InvalidData;
        }

        Vector<uint8> fileData;
        fileData.resize(static_cast<usize>(length));
        usize const bytesRead = source.stream->read(fileData.asMutablePointer(), fileData.getCount());

        if (bytesRead != fileData.getCount())
        {
            return Data::DecoderError::IoError;
        }

        ByteStream stream(fileData.asPointer(), fileData.getCount());

        uint16 const fileSize = stream.readUInt16BE();
        if (fileSize == 0)
        {
            stream.seek(static_cast<int64>(512 + 2));
        }

        imageRect.top = stream.readInt16BE();
        imageRect.left = stream.readInt16BE();
        imageRect.bottom = stream.readInt16BE();
        imageRect.right = stream.readInt16BE();

        opcodes.removeAll();
        setupOpcodesNormal();

        continueParsing = true;
        palette.removeAll();

        for (uint32 opNum = 0; continueParsing && stream.getPosition() < stream.getLength(); ++opNum)
        {
            uint16 opcode = 0;
            if (version != 1)
            {
                opcode = stream.readUInt16BE();
            }
            else
            {
                opcode = stream.readUInt8();
            }

            if (opNum == 0 && (opcode != 0x0011 && opcode != 0x1101))
            {
                MOSAIC_LOG_ERROR("PICT", "Cannot find PICT version opcode");
                return Data::DecoderError::InvalidData;
            }
            else if (opNum == 1 && version == 2 && opcode != 0x0C00)
            {
                MOSAIC_LOG_ERROR("PICT", "Cannot find PICT header opcode");
                return Data::DecoderError::InvalidData;
            }

            int64 const startPos = stream.getPosition();

            bool found = false;
            for (auto const& opcodeInfo : opcodes)
            {
                if (opcodeInfo.opcode == opcode)
                {
                    (this->*(opcodeInfo.function))(stream);
                    found = true;
                        break;
                }
            }

            if (!found)
            {
                MOSAIC_LOG_WARNING("PICT", "Unknown PICT opcode: 0x{:04X}", opcode);
            }

            if (version == 2)
            {
                int64 const bytesRead = stream.getPosition() - startPos;
                if ((bytesRead & 1) != 0)
                {
                    stream.skip(1);
                }
            }
        }

        if (outputSurface.isEmpty())
        {
            return Data::DecoderError::UnsupportedFormat;
        }

        image = makeUnique<Data::Image>();

        Data::PixelFormat format = Data::PixelFormat::Unknown;
        int channels = 0;

        if (surfaceBytesPerPixel == 1)
        {
            imageBuffer.resize(static_cast<usize>(surfaceWidth) * surfaceHeight * 4);
            
            for (int i = 0; i < surfaceWidth * surfaceHeight; ++i)
            {
                uint8 const index = outputSurface[i];
                if (index < palette.colorCount)
                {
                    imageBuffer[i * 4 + 0] = palette.data[index * 4 + 0];
                    imageBuffer[i * 4 + 1] = palette.data[index * 4 + 1];
                    imageBuffer[i * 4 + 2] = palette.data[index * 4 + 2];
                    imageBuffer[i * 4 + 3] = 255;
                }
                else
                {
                    imageBuffer[i * 4 + 0] = 0;
                    imageBuffer[i * 4 + 1] = 0;
                    imageBuffer[i * 4 + 2] = 0;
                    imageBuffer[i * 4 + 3] = 255;
                }
            }

            format = Data::PixelFormat::RGBA8;
            channels = 4;
        }
        else if (surfaceBytesPerPixel == 2)
        {
            imageBuffer.resize(static_cast<usize>(surfaceWidth) * surfaceHeight * 4);
            
            for (int i = 0; i < surfaceWidth * surfaceHeight; ++i)
            {
                uint16 const pixel = readUInt16(outputSurface.asPointer() + static_cast<usize>(i) * 2);
                
                uint8 const r = ((pixel >> 10) & 0x1F) << 3;
                uint8 const g = ((pixel >> 5) & 0x1F) << 3;
                uint8 const b = (pixel & 0x1F) << 3;
                
                imageBuffer[i * 4 + 0] = r;
                imageBuffer[i * 4 + 1] = g;
                imageBuffer[i * 4 + 2] = b;
                imageBuffer[i * 4 + 3] = 255;
            }

            format = Data::PixelFormat::RGBA8;
            channels = 4;
        }
        else if (surfaceBytesPerPixel == 3)
        {
            imageBuffer.resize(static_cast<usize>(surfaceWidth) * surfaceHeight * 4);
            
            for (int i = 0; i < surfaceWidth * surfaceHeight; ++i)
            {
                imageBuffer[i * 4 + 0] = outputSurface[i * 3 + 0];
                imageBuffer[i * 4 + 1] = outputSurface[i * 3 + 1];
                imageBuffer[i * 4 + 2] = outputSurface[i * 3 + 2];
                imageBuffer[i * 4 + 3] = 255;
            }

            format = Data::PixelFormat::RGBA8;
            channels = 4;
        }

        Data::ImageFrame frame;
        frame.image.width = surfaceWidth;
        frame.image.height = surfaceHeight;
        frame.image.channels = channels;
        frame.image.bitDepth = 8;
        frame.image.format = format;
        frame.image.stride = surfaceWidth * channels;

        image->frames.pushBack(frame);

        return makeSuccess<Data::DecoderError>();
    }

    Result<Data::FrameBuffer, Data::DecoderError> PictImageDecoder::getFrameBuffer(int frameIndex) const
    {
        if (frameIndex != 0 || image == nullptr || imageBuffer.isEmpty())
        {
            return Data::DecoderError::InvalidData;
        }

        Data::FrameBuffer frameBuffer;
        frameBuffer.data = imageBuffer.asPointer();
        frameBuffer.width = image->frames[0].image.width;
        frameBuffer.height = image->frames[0].image.height;
        frameBuffer.stride = image->frames[0].image.stride;
        frameBuffer.format = image->frames[0].image.format;

        return frameBuffer;
    }
}
