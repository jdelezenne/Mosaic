#pragma once

#include "PictFormat.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Builtins/Data/Palette.hpp"
#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Data/ImageDecoder.hpp"

namespace Mosaic::Pict
{

    class ByteStream final
    {
    private:
        uint8 const* data;
        usize size;
        usize position = 0;

    public:
        ByteStream(uint8 const* data, usize size)
            : data(data)
            , size(size)
        {
        }

        uint8 readUInt8()
        {
            if (position >= size)
            {
                return 0;
            }
            return data[position++];
        }

        int16 readInt16BE()
        {
            return static_cast<int16>(readUInt16BE());
        }

        uint16 readUInt16BE()
        {
            if (position + 2 > size)
            {
                position = size;
                return 0;
            }
            uint16 const value = static_cast<uint16>((data[position] << 8) | data[position + 1]);
            position += 2;
            return value;
        }

        uint32 readUInt32BE()
        {
            if (position + 4 > size)
            {
                position = size;
                return 0;
            }
            uint32 const value = (static_cast<uint32>(data[position]) << 24) |
                                 (static_cast<uint32>(data[position + 1]) << 16) |
                                 (static_cast<uint32>(data[position + 2]) << 8) |
                                 static_cast<uint32>(data[position + 3]);
            position += 4;
            return value;
        }

        usize read(void* buffer, usize count)
        {
            if (position >= size)
            {
                return 0;
            }

            usize const remaining = size - position;
            usize const toRead = count < remaining ? count : remaining;

            std::memcpy(buffer, data + position, toRead);
            position += toRead;
            return toRead;
        }

        void skip(usize count)
        {
            position += count;
            if (position > size)
            {
                position = size;
            }
        }

        usize getPosition() const
        {
            return position;
        }

        usize getLength() const
        {
            return size;
        }

        bool seek(int64 offset)
        {
            if (offset < 0 || static_cast<usize>(offset) > size)
            {
                return false;
            }
            position = static_cast<usize>(offset);
            return true;
        }
    };

    class PictImageDecoder final : public ImageDecoder
    {
    private:
        UniquePtr<Data::Image> image;
        Vector<uint8> imageBuffer;
        Rect imageRect;
        Data::Palette palette;
        uint8 penPattern[8] = {};
        Vector<uint8> outputSurface;
        int surfaceWidth = 0;
        int surfaceHeight = 0;
        int surfaceBytesPerPixel = 0;
        bool continueParsing = true;
        int version = 2;

        using OpcodeFunction = void (PictImageDecoder::*)(ByteStream& stream);
        
        struct OpcodeInfo final
        {
            uint16 opcode;
            OpcodeFunction function;
            char const* description;
        };

        Vector<OpcodeInfo> opcodes;

        void setupOpcodesCommon();
        void setupOpcodesNormal();

        void opcodeNop(ByteStream& stream);
        void opcodeClip(ByteStream& stream);
        void opcodeTxFont(ByteStream& stream);
        void opcodeTxFace(ByteStream& stream);
        void opcodePnSize(ByteStream& stream);
        void opcodePnPat(ByteStream& stream);
        void opcodeTxSize(ByteStream& stream);
        void opcodeTxRatio(ByteStream& stream);
        void opcodeVersionOp(ByteStream& stream);
        void opcodeVersionOp1(ByteStream& stream);
        void opcodeShortLine(ByteStream& stream);
        void opcodeShortLineFrom(ByteStream& stream);
        void opcodeLongText(ByteStream& stream);
        void opcodeBitsRgn(ByteStream& stream);
        void opcodePackBitsRgn(ByteStream& stream);
        void opcodeShortComment(ByteStream& stream);
        void opcodeLongComment(ByteStream& stream);
        void opcodeOpEndPic(ByteStream& stream);
        void opcodeHeaderOp(ByteStream& stream);
        void opcodeBitsRect(ByteStream& stream);
        void opcodePackBitsRect(ByteStream& stream);
        void opcodeDirectBitsRect(ByteStream& stream);

        void unpackBitsRectOrRgn(ByteStream& stream, bool compressed, bool hasRegion);
        void unpackBits(ByteStream& stream, bool compressed, bool hasRegion);
        void unpackBitsRect(ByteStream& stream, bool withPalette, PixMap pixMap);
        void unpackBitsLine(uint8* out, uint32 length, ByteStream& data, uint8 bitsPerPixel, uint8 bytesPerPixel);
        void skipBitsRect(ByteStream& stream, bool withPalette);
        void outputPixelBuffer(uint8*& out, uint8 value, uint8 bitsPerPixel);

        PixMap readPixMap(ByteStream& stream, bool hasBaseAddr, bool hasRowBytes);
        PixMap readRowBytes(ByteStream& stream, bool hasBaseAddr);

    public:
        Data::Image const* getImage() const override
        {
            return image.get();
        }

        ErrorResult<Data::DecoderError> decode() override;
        Result<Data::FrameBuffer, Data::DecoderError> getFrameBuffer(int frameIndex) const override;
    };
}
