#include "PngImageDecoder.hpp"
#include "PngFormat.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Ark/Compression/Deflate.hpp"
#include "Ark/Cryptography/Crc32.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Storage/StreamReader.hpp"

namespace Mosaic::Png
{
    namespace
    {
        struct ApngFcTL
        {
            uint32 sequence = 0;
            uint32 width = 0;
            uint32 height = 0;
            uint32 xOffset = 0;
            uint32 yOffset = 0;
            uint16 delayNum = 0;
            uint16 delayDen = 0;
            uint8 disposeOp = 0; // 0: none, 1: background, 2: previous
            uint8 blendOp = 0;   // 0: source, 1: over
        };

        struct FrameData
        {
            bool hasControl = false;
            ApngFcTL control{};
            Vector<Vector<uint8>> idatLikeChunks;
        };

        void unfilterScanlines(uint8* data, uint32 /*width*/, uint32 height, uint32 bpp, uint32 stride)
        {
            for (uint32 y = 0; y < height; ++y)
            {
                uint8* row = data + y * stride;
                uint8 const filter = row[0];
                uint8* cur = row + 1;
                uint8 const* prev = (y > 0) ? (row - stride + 1) : nullptr;
                auto paeth = [](int a, int b, int c) -> uint8
                {
                    int p = a + b - c;
                    int pa = std::abs(p - a);
                    int pb = std::abs(p - b);
                    int pc = std::abs(p - c);

                    if (pa <= pb && pa <= pc)
                    {
                        return static_cast<uint8>(a);
                    }

                    if (pb <= pc)
                    {
                        return static_cast<uint8>(b);
                    }

                    return static_cast<uint8>(c);
                };

                switch (filter)
                {
                    case 0: // None
                        break;
                    case 1: // Sub
                    {
                        for (uint32 x = 0; x < stride - 1; ++x)
                        {
                            uint8 left = (x >= bpp) ? cur[x - bpp] : 0;
                            cur[x] = static_cast<uint8>(cur[x] + left);
                        }
                        break;
                    }
                    case 2: // Up
                    {
                        if (prev != nullptr)
                        {
                            for (uint32 x = 0; x < stride - 1; ++x)
                            {
                                cur[x] = static_cast<uint8>(cur[x] + prev[x]);
                            }
                        }
                        break;
                    }
                    case 3: // Average
                    {
                        for (uint32 x = 0; x < stride - 1; ++x)
                        {
                            uint8 left = (x >= bpp) ? cur[x - bpp] : 0;
                            uint8 up = (prev != nullptr) ? prev[x] : 0;
                            cur[x] = static_cast<uint8>(cur[x] + static_cast<uint8>((static_cast<int>(left) + static_cast<int>(up)) / 2));
                        }
                        break;
                    }
                    case 4: // Paeth
                    {
                        for (uint32 x = 0; x < stride - 1; ++x)
                        {
                            uint8 left = (x >= bpp) ? cur[x - bpp] : 0;
                            uint8 up = (prev != nullptr) ? prev[x] : 0;
                            uint8 upLeft = (prev != nullptr && x >= bpp) ? prev[x - bpp] : 0;
                            cur[x] = static_cast<uint8>(cur[x] + paeth(left, up, upLeft));
                        }
                        break;
                    }
                    default:
                        break;
                }
            }
        }

        inline int clampDelayMs(uint16 num, uint16 den)
        {
            uint32 const d = (den == 0) ? 100u : static_cast<uint32>(den);
            uint32 const ms = static_cast<uint32>((1000ull * static_cast<uint64>(num)) / d);
            if (ms == 0)
            {
                return 10;
            }

            return static_cast<int>(std::min<uint32>(ms, static_cast<uint32>(std::numeric_limits<int>::max())));
        }

        inline void alphaBlitOver(uint8* dstRgba, uint8 const* srcRgba, uint32 w, uint32 h, uint32 dstStride, uint32 srcStride, uint32 x, uint32 y)
        {
            for (uint32 row = 0; row < h; ++row)
            {
                uint8* d = dstRgba + ((y + row) * dstStride + x * 4u);
                uint8 const* s = srcRgba + (row * srcStride);
                for (uint32 col = 0; col < w; ++col)
                {
                    uint32 const sa = s[3];
                    uint32 const da = d[3];

                    if (sa == 255)
                    {
                        d[0] = s[0];
                        d[1] = s[1];
                        d[2] = s[2];
                        d[3] = 255;
                    }
                    else if (sa != 0)
                    {
                        uint32 const invSa = 255u - sa;
                        uint32 const outA = sa + static_cast<uint32>((da * invSa + 127u) / 255u);
                        if (outA == 0)
                        {
                            d[0] = 0;
                            d[1] = 0;
                            d[2] = 0;
                            d[3] = 0;
                        }
                        else
                        {
                            uint32 const premulSr = static_cast<uint32>(s[0]) * sa;
                            uint32 const premulSg = static_cast<uint32>(s[1]) * sa;
                            uint32 const premulSb = static_cast<uint32>(s[2]) * sa;
                            uint32 const premulDr = static_cast<uint32>(d[0]) * da;
                            uint32 const premulDg = static_cast<uint32>(d[1]) * da;
                            uint32 const premulDb = static_cast<uint32>(d[2]) * da;
                            uint32 const outPr = premulSr + static_cast<uint32>((premulDr * invSa + 127u) / 255u);
                            uint32 const outPg = premulSg + static_cast<uint32>((premulDg * invSa + 127u) / 255u);
                            uint32 const outPb = premulSb + static_cast<uint32>((premulDb * invSa + 127u) / 255u);
                            uint32 const r = (outPr + outA / 2u) / outA;
                            uint32 const g = (outPg + outA / 2u) / outA;
                            uint32 const b = (outPb + outA / 2u) / outA;
                            d[0] = static_cast<uint8>(std::min<uint32>(255u, r));
                            d[1] = static_cast<uint8>(std::min<uint32>(255u, g));
                            d[2] = static_cast<uint8>(std::min<uint32>(255u, b));
                            d[3] = static_cast<uint8>(std::min<uint32>(255u, outA));
                        }
                    }
                    s += 4;
                    d += 4;
                }
            }
        }

        inline void blitSource(uint8* dstRgba, uint8 const* srcRgba, uint32 w, uint32 h, uint32 dstStride, uint32 srcStride, uint32 x, uint32 y)
        {
            for (uint32 row = 0; row < h; ++row)
            {
                uint8* d = dstRgba + ((y + row) * dstStride + x * 4u);
                uint8 const* s = srcRgba + (row * srcStride);
                std::memcpy(d, s, static_cast<usize>(w) * 4u);
            }
        }

        static void clearRect(uint8* dstRgba, uint32 w, uint32 h, uint32 dstStride, uint32 x, uint32 y)
        {
            for (uint32 row = 0; row < h; ++row)
            {
                uint8* d = dstRgba + ((y + row) * dstStride + x * 4u);
                std::memset(d, 0, static_cast<usize>(w) * 4u);
            }
        }

        static void expandToRgba(uint8 const* src, uint32 w, uint32 h, uint8 colorType, uint8 bitDepth, uint32 channels, Optional<Data::Palette> const& palette, Vector<uint8> const& trns, Vector<uint8>& outRgba)
        {
            outRgba.resize(static_cast<usize>(w) * static_cast<usize>(h) * 4u);
            if (colorType == static_cast<uint8>(ColorType::Palette))
            {
                for (uint32 y = 0; y < h; ++y)
                {
                    uint8 const* s = src + static_cast<usize>(y) * w;
                    uint8* d = outRgba.asMutablePointer() + static_cast<usize>(y) * w * 4u;

                    for (uint32 x = 0; x < w; ++x)
                    {
                        uint8 const idx = s[x];
                        usize const pi = static_cast<usize>(idx) * 4u;
                        if (palette.hasValue() && pi + 3 < palette.getValue().data.getCount())
                        {
                            d[0] = palette.getValue().data[pi + 0];
                            d[1] = palette.getValue().data[pi + 1];
                            d[2] = palette.getValue().data[pi + 2];
                            d[3] = palette.getValue().data[pi + 3];
                        }
                        else
                        {
                            d[0] = d[1] = d[2] = 0;
                            d[3] = 255;
                        }
                        d += 4;
                    }
                }
                return;
            }

            if (channels == 1)
            {
                // Gray
                usize const bps = (bitDepth + 7u) / 8u;
                uint16 trGray16 = 0;
                bool useTrns = false;
                if (!trns.isEmpty())
                {
                    if (trns.getCount() >= 2)
                    {
                        trGray16 = static_cast<uint16>((static_cast<uint16>(trns[0]) << 8) | static_cast<uint16>(trns[1]));
                        useTrns = true;
                    }
                }
                for (uint32 y = 0; y < h; ++y)
                {
                    uint8 const* s = src + static_cast<usize>(y) * static_cast<usize>(w) * bps;
                    uint8* d = outRgba.asMutablePointer() + static_cast<usize>(y) * static_cast<usize>(w) * 4u;

                    for (uint32 x = 0; x < w; ++x)
                    {
                        uint8 g = 0;
                        if (bitDepth == 8)
                        {
                            g = s[x];
                        }
                        else if (bitDepth == 16)
                        {
                            g = s[x * 2];
                        }
                        d[0] = g;
                        d[1] = g;
                        d[2] = g;
                        if (useTrns)
                        {
                            if (bitDepth == 8)
                            {
                                uint8 t = static_cast<uint8>(trGray16 >> 8);
                                d[3] = (g == t) ? 0u : 255u;
                            }
                            else if (bitDepth == 16)
                            {
                                uint16 gv = static_cast<uint16>((static_cast<uint16>(s[x * 2]) << 8) | static_cast<uint16>(s[x * 2 + 1]));
                                d[3] = (gv == trGray16) ? 0u : 255u;
                            }
                            else
                            {
                                d[3] = 255u;
                            }
                        }
                        else
                        {
                            d[3] = 255u;
                        }
                        d += 4;
                    }
                }
                return;
            }

            if (channels == 2)
            {
                // Gray+Alpha (8 or 16 bit)
                usize const bps = (bitDepth + 7u) / 8u;
                for (uint32 y = 0; y < h; ++y)
                {
                    uint8 const* s = src + static_cast<usize>(y) * static_cast<usize>(w) * bps * 2u;
                    uint8* d = outRgba.asMutablePointer() + static_cast<usize>(y) * static_cast<usize>(w) * 4u;

                    for (uint32 x = 0; x < w; ++x)
                    {
                        uint8 g = (bitDepth == 16) ? s[x * 4] : s[x * 2];
                        uint8 a = (bitDepth == 16) ? s[x * 4 + 2] : s[x * 2 + 1];
                        d[0] = g;
                        d[1] = g;
                        d[2] = g;
                        d[3] = a;
                        d += 4;
                    }
                }
                return;
            }

            if (channels == 3)
            {
                // RGB (8 or 16)
                usize const bps = (bitDepth + 7u) / 8u;
                uint16 trR16 = 0, trG16 = 0, trB16 = 0;
                bool useTrns = false;
                if (!trns.isEmpty())
                {
                    if (trns.getCount() >= 6)
                    {
                        trR16 = static_cast<uint16>((static_cast<uint16>(trns[0]) << 8) | static_cast<uint16>(trns[1]));
                        trG16 = static_cast<uint16>((static_cast<uint16>(trns[2]) << 8) | static_cast<uint16>(trns[3]));
                        trB16 = static_cast<uint16>((static_cast<uint16>(trns[4]) << 8) | static_cast<uint16>(trns[5]));
                        useTrns = true;
                    }
                }
                for (uint32 y = 0; y < h; ++y)
                {
                    uint8 const* s = src + static_cast<usize>(y) * static_cast<usize>(w) * bps * 3u;
                    uint8* d = outRgba.asMutablePointer() + static_cast<usize>(y) * static_cast<usize>(w) * 4u;

                    for (uint32 x = 0; x < w; ++x)
                    {
                        uint8 r = (bitDepth == 16) ? s[x * 6 + 0] : s[x * 3 + 0];
                        uint8 g = (bitDepth == 16) ? s[x * 6 + 2] : s[x * 3 + 1];
                        uint8 b = (bitDepth == 16) ? s[x * 6 + 4] : s[x * 3 + 2];
                        d[0] = r;
                        d[1] = g;
                        d[2] = b;
                        if (useTrns)
                        {
                            if (bitDepth == 8)
                            {
                                uint8 tr = static_cast<uint8>(trR16 >> 8);
                                uint8 tg = static_cast<uint8>(trG16 >> 8);
                                uint8 tb = static_cast<uint8>(trB16 >> 8);
                                d[3] = (r == tr && g == tg && b == tb) ? 0u : 255u;
                            }
                            else if (bitDepth == 16)
                            {
                                uint16 rv = static_cast<uint16>((static_cast<uint16>(s[x * 6 + 0]) << 8) | static_cast<uint16>(s[x * 6 + 1]));
                                uint16 gv = static_cast<uint16>((static_cast<uint16>(s[x * 6 + 2]) << 8) | static_cast<uint16>(s[x * 6 + 3]));
                                uint16 bv = static_cast<uint16>((static_cast<uint16>(s[x * 6 + 4]) << 8) | static_cast<uint16>(s[x * 6 + 5]));
                                d[3] = (rv == trR16 && gv == trG16 && bv == trB16) ? 0u : 255u;
                            }
                            else
                            {
                                d[3] = 255u;
                            }
                        }
                        else
                        {
                            d[3] = 255u;
                        }
                        d += 4;
                    }
                }
                return;
            }

            if (channels == 4)
            {
                // RGBA (8 or 16)
                usize const bps = (bitDepth + 7u) / 8u;
                for (uint32 y = 0; y < h; ++y)
                {
                    uint8 const* s = src + static_cast<usize>(y) * static_cast<usize>(w) * bps * 4u;
                    uint8* d = outRgba.asMutablePointer() + static_cast<usize>(y) * static_cast<usize>(w) * 4u;

                    for (uint32 x = 0; x < w; ++x)
                    {
                        if (bps == 2)
                        {
                            d[0] = s[x * 8 + 0];
                            d[1] = s[x * 8 + 2];
                            d[2] = s[x * 8 + 4];
                            d[3] = s[x * 8 + 6];
                        }
                        else
                        {
                            d[0] = s[x * 4 + 0];
                            d[1] = s[x * 4 + 1];
                            d[2] = s[x * 4 + 2];
                            d[3] = s[x * 4 + 3];
                        }
                        d += 4;
                    }
                }
            }
        }

        inline uint8 fromU16ToU8(uint16 v)
        {
            // round to nearest: (v + 128) / 257
            return static_cast<uint8>((static_cast<uint32>(v) + 128u) / 257u);
        }

        inline uint8 scaleSubByte(uint8 v, uint8 bits)
        {
            if (bits == 1)
                return v ? 255u : 0u;
            if (bits == 2)
                return static_cast<uint8>(v * 85u);
            if (bits == 4)
                return static_cast<uint8>(v * 17u);
            return v;
        }

        static void deinterlaceAdam7(uint8 const* interlacedRaw, uint32 w, uint32 h, uint8 colorType, uint8 bitDepth, uint32 channels, Vector<uint8>& outPlanar)
        {
            struct Pass
            {
                uint32 x0, y0, sx, sy;
            };
            static Pass const passes[7] = {
                {0, 0, 8, 8},
                {4, 0, 8, 8},
                {0, 4, 4, 8},
                {2, 0, 4, 4},
                {0, 2, 2, 4},
                {1, 0, 2, 2},
                {0, 1, 1, 2},
            };

            uint32 const samplesPerPixel = channels;
            bool const isIndexed = (colorType == static_cast<uint8>(ColorType::Palette));
            uint32 const outSamplesPerPixel = isIndexed ? 1u : samplesPerPixel;
            outPlanar.replaceAll(static_cast<usize>(w) * static_cast<usize>(h) * outSamplesPerPixel, 0);

            usize offset = 0;

            for (int pi = 0; pi < 7; ++pi)
            {
                Pass const& p = passes[pi];
                if (p.x0 >= w || p.y0 >= h)
                {
                    continue;
                }
                uint32 const pw = (w - p.x0 + p.sx - 1) / p.sx;
                uint32 const ph = (h - p.y0 + p.sy - 1) / p.sy;
                if (pw == 0 || ph == 0)
                {
                    continue;
                }
                uint32 const bitsPerPixel = (bitDepth < 8) ? bitDepth : (bitDepth * samplesPerPixel);
                uint32 const rowSize = static_cast<uint32>(((static_cast<uint64>(pw) * bitsPerPixel) + 7ull) / 8ull);
                uint32 const stride = 1u + rowSize;

                // Make a mutable copy for unfilter
                Vector<uint8> passBuf;
                passBuf.resize(static_cast<usize>(ph) * stride);
                std::memcpy(passBuf.asMutablePointer(), interlacedRaw + offset, passBuf.getCount());
                unfilterScanlines(passBuf.asMutablePointer(), pw, ph, std::max(1u, (bitDepth * samplesPerPixel) / 8u), stride);
                offset += passBuf.getCount();

                for (uint32 y = 0; y < ph; ++y)
                {
                    uint8 const* row = passBuf.asMutablePointer() + static_cast<usize>(y) * stride + 1;

                    if (bitDepth < 8)
                    {
                        // Extract indices/gray and store as one byte per pixel
                        for (uint32 x = 0; x < pw; ++x)
                        {
                            uint32 const bitIndex = x * bitDepth;
                            uint32 const byteIndex = bitIndex >> 3;
                            uint8 const bitOffset = static_cast<uint8>(bitIndex & 7u);
                            uint8 v = 0;

                            if (bitDepth == 1)
                            {
                                v = static_cast<uint8>((row[byteIndex] >> (7u - bitOffset)) & 0x01u);
                            }
                            else if (bitDepth == 2)
                            {
                                v = static_cast<uint8>((row[byteIndex] >> (6u - bitOffset)) & 0x03u);
                            }
                            else if (bitDepth == 4)
                            {
                                v = static_cast<uint8>((row[byteIndex] >> (4u - bitOffset)) & 0x0Fu);
                            }
                            // For indexed, keep index; for gray, scale to 8-bit
                            uint8 outv = isIndexed ? v : scaleSubByte(v, bitDepth);
                            uint32 const ox = p.x0 + x * p.sx;
                            uint32 const oy = p.y0 + y * p.sy;
                            outPlanar[static_cast<usize>(oy) * w + ox] = outv;
                        }
                    }
                    else if (bitDepth == 8)
                    {
                        for (uint32 x = 0; x < pw; ++x)
                        {
                            uint32 const ox = p.x0 + x * p.sx;
                            uint32 const oy = p.y0 + y * p.sy;
                            usize dstIndex = (static_cast<usize>(oy) * w + ox) * outSamplesPerPixel;
                            usize srcIndex = static_cast<usize>(x) * samplesPerPixel;
                            for (uint32 c = 0; c < outSamplesPerPixel; ++c)
                            {
                                outPlanar[dstIndex + c] = row[srcIndex + c];
                            }
                        }
                    }
                    else if (bitDepth == 16)
                    {
                        for (uint32 x = 0; x < pw; ++x)
                        {
                            uint32 const ox = p.x0 + x * p.sx;
                            uint32 const oy = p.y0 + y * p.sy;
                            usize dstIndex = (static_cast<usize>(oy) * w + ox) * outSamplesPerPixel;
                            usize srcIndex = static_cast<usize>(x) * samplesPerPixel * 2u;
                            for (uint32 c = 0; c < outSamplesPerPixel; ++c)
                            {
                                uint16 v = static_cast<uint16>((static_cast<uint16>(row[srcIndex + c * 2u]) << 8) | static_cast<uint16>(row[srcIndex + c * 2u + 1u]));
                                outPlanar[dstIndex + c] = fromU16ToU8(v);
                            }
                        }
                    }
                }
            }
        }
    }

    ErrorResult<Data::DecoderError> PngImageDecoder::decode()
    {
        StreamReader reader(*getSource().stream);

        uint8 signature[8];
        if (!reader.readBytes(signature, 8))
        {
            return Data::DecoderError::InvalidData;
        }

        if (std::memcmp(signature, PngSignature, 8) != 0)
        {
            return Data::DecoderError::UnsupportedFormat;
        }

        struct ChunkInfo
        {
            uint8 type[4];
            Vector<uint8> data;
        };

        Vector<ChunkInfo> chunks;

        Ihdr ih{};
        Data::Palette palette;
        Vector<uint8> trns;
        Vector<uint8> idat;
        float gamma = 0.0f;
        float chrWhitePointX = 0.0f, chrWhitePointY = 0.0f;
        float chrRedX = 0.0f, chrRedY = 0.0f;
        float chrGreenX = 0.0f, chrGreenY = 0.0f;
        float chrBlueX = 0.0f, chrBlueY = 0.0f;
        bool hasChr = false;
        uint32 physX = 0, physY = 0;
        uint8 bitDepth = 0;
        uint8 colorType = 0;
        uint8 interlace = 0;
        bool hasAcTL = false;
        uint32 playCount = 0;

        while (true)
        {
            uint8 lengthBytes[4];
            if (!reader.readBytes(lengthBytes, 4))
            {
                return Data::DecoderError::InvalidData;
            }

            uint32 const length = readBeU32(lengthBytes);

            uint8 type[4];
            if (!reader.readBytes(type, 4))
            {
                return Data::DecoderError::InvalidData;
            }

            Vector<uint8> chunkData;
            if (length > 0)
            {
                chunkData.resize(length);
                if (!reader.readBytes(chunkData.asMutablePointer(), chunkData.getCount()))
                {
                    return Data::DecoderError::InvalidData;
                }
            }

            uint8 crcBytes[4];
            if (!reader.readBytes(crcBytes, 4))
            {
                return Data::DecoderError::InvalidData;
            }

            uint32 const crcExpected = readBeU32(crcBytes);

            Vector<uint8> crcData;
            crcData.insert(crcData.end(), type, type + 4);
            if (length > 0)
            {
                crcData.insert(crcData.end(), chunkData.asPointer(), chunkData.asPointer() + chunkData.getCount());
            }
            uint32 const crc = Ark::Cryptography::crc32Compute(crcData.asMutablePointer(), crcData.getCount());

            if (crc != crcExpected)
            {
                return makeError(Data::DecoderError::InvalidData);
            }

            ChunkInfo chunk;
            std::memcpy(chunk.type, type, 4);
            chunk.data = chunkData;
            chunks.append(std::move(chunk));

            uint8 const* data = chunkData.asPointer();

            if (type[0] == 'I' && type[1] == 'H' && type[2] == 'D' && type[3] == 'R')
            {
                if (length != 13)
                {
                    return makeError(Data::DecoderError::InvalidData);
                }

                ih.width = readBeU32(data + 0);
                ih.height = readBeU32(data + 4);
                ih.bitDepth = data[8];
                ih.colorType = data[9];
                ih.compressionMethod = data[10];
                ih.filterMethod = data[11];
                ih.interlaceMethod = data[12];
                bitDepth = ih.bitDepth;
                colorType = ih.colorType;
                interlace = ih.interlaceMethod;
                if (ih.compressionMethod != 0 || ih.filterMethod != 0)
                {
                    return makeError(Data::DecoderError::InvalidData);
                }
                if (ih.interlaceMethod > 1)
                {
                    return makeError(Data::DecoderError::InvalidData);
                }
            }
            else if (type[0] == 'P' && type[1] == 'L' && type[2] == 'T' && type[3] == 'E')
            {
                if (length % 3 != 0)
                {
                    return makeError(Data::DecoderError::InvalidData);
                }

                usize const count = length / 3;
                palette.format = Data::PaletteFormat::RGBA8;
                palette.colorCount = count;
                palette.data.resize(count * 4);
                for (usize i = 0; i < count; ++i)
                {
                    palette.data[i * 4 + 0] = data[i * 3 + 0];
                    palette.data[i * 4 + 1] = data[i * 3 + 1];
                    palette.data[i * 4 + 2] = data[i * 3 + 2];
                    palette.data[i * 4 + 3] = 255;
                }
            }
            else if (type[0] == 't' && type[1] == 'R' && type[2] == 'N' && type[3] == 'S')
            {
                trns.replaceAll(data, data + length);
            }
            else if (type[0] == 'I' && type[1] == 'D' && type[2] == 'A' && type[3] == 'T')
            {
                idat.insert(idat.end(), data, data + length);
            }
            else if (type[0] == 'g' && type[1] == 'A' && type[2] == 'M' && type[3] == 'A')
            {
                if (length == 4)
                {
                    uint32 g = readBeU32(data);

                    if (g != 0)
                    {
                        gamma = static_cast<float>(g) / 100000.0f;
                    }
                }
            }
            else if (type[0] == 'c' && type[1] == 'H' && type[2] == 'R' && type[3] == 'M')
            {
                if (length == 32)
                {
                    auto rd = [](uint8 const* p) -> float
                    {
                        return static_cast<float>(readBeU32(p)) / 100000.0f;
                    };
                    chrWhitePointX = rd(data + 0);
                    chrWhitePointY = rd(data + 4);
                    chrRedX = rd(data + 8);
                    chrRedY = rd(data + 12);
                    chrGreenX = rd(data + 16);
                    chrGreenY = rd(data + 20);
                    chrBlueX = rd(data + 24);
                    chrBlueY = rd(data + 28);
                    hasChr = true;
                }
            }
            else if (type[0] == 'p' && type[1] == 'H' && type[2] == 'Y' && type[3] == 's')
            {
                if (length == 9)
                {
                    physX = readBeU32(data + 0);
                    physY = readBeU32(data + 4);
                    (void)physX;
                    (void)physY; // no direct field now
                }
            }
            else if (type[0] == 'a' && type[1] == 'c' && type[2] == 'T' && type[3] == 'L')
            {
                if (length >= 8)
                {
                    uint32 const numFrames = readBeU32(data + 0);
                    (void)numFrames;
                    playCount = readBeU32(data + 4);
                    hasAcTL = true;
                }
            }
            else if (type[0] == 't' && type[1] == 'I' && type[2] == 'M' && type[3] == 'E')
            {
            }

            bool const isIEND = (type[0] == 'I' && type[1] == 'E' && type[2] == 'N' && type[3] == 'D');
            if (isIEND)
            {
                break;
            }
        }

        if (ih.width == 0 || ih.height == 0 || idat.isEmpty())
        {
            return makeError(Data::DecoderError::InvalidData);
        }

        uint32 channels = 0;
        bool indexed = false;
        switch (colorType)
        {
            case static_cast<uint8>(ColorType::Grayscale):
                channels = 1;
                break;
            case static_cast<uint8>(ColorType::RGB):
                channels = 3;
                break;
            case static_cast<uint8>(ColorType::Palette):
                channels = 1;
                indexed = true;
                break;
            case static_cast<uint8>(ColorType::GrayscaleAlpha):
                channels = 2;
                break;
            case static_cast<uint8>(ColorType::RGBA):
                channels = 4;
                break;
            default:
                return makeError(Data::DecoderError::InvalidData);
        }

        uint32 const bitsPerSample = bitDepth;
        uint32 const bitsPerPixel = bitsPerSample * channels;
        uint32 const strideBytes = 1 + static_cast<uint32>(((static_cast<uint64>(ih.width) * bitsPerPixel) + 7ull) / 8ull);
        uint64 const rawSize = static_cast<uint64>(strideBytes) * static_cast<uint64>(ih.height);

        Vector<uint8> raw;
        raw.resize(static_cast<usize>(rawSize));
        usize actual = 0;
        Ark::Compression::DeflateParams params{
            .input = idat.asMutablePointer(),
            .inputSize = idat.getCount(),
            .output = raw.asMutablePointer(),
            .outputCapacity = raw.getCount(),
            .outputSize = &actual,
            .rawDeflate = false,
        };

        if (!Ark::Compression::deflateDecompress(params) || actual != raw.getCount())
        {
            return makeError(Data::DecoderError::InvalidData);
        }

        Data::ImageBuffer imageBuffer;
        imageBuffer.width = static_cast<int>(ih.width);
        imageBuffer.height = static_cast<int>(ih.height);
        imageBuffer.bitDepth = bitsPerSample;
        imageBuffer.channels = static_cast<int>(channels);

        Vector<uint8> pixels;

        if (ih.interlaceMethod == 1)
        {
            // Adam7
            if (indexed)
            {
                Vector<uint8> indices;
                deinterlaceAdam7(raw.asMutablePointer(), ih.width, ih.height, colorType, bitDepth, channels, indices);
                imageBuffer.format = Data::PixelFormat::Indexed8;
                imageBuffer.stride = static_cast<int>(ih.width);
                pixels = std::move(indices);
                imageBuffer.palette = std::move(palette);
                if (!trns.isEmpty() && imageBuffer.palette.hasValue())
                {
                    for (usize i = 0; i < imageBuffer.palette.getValue().data.getCount() / 4 && i < trns.getCount(); ++i)
                    {
                        imageBuffer.palette.getValue().data[i * 4 + 3] = trns[i];
                    }
                }
            }
            else
            {
                Vector<uint8> planar8;
                deinterlaceAdam7(raw.asMutablePointer(), ih.width, ih.height, colorType, bitDepth, channels, planar8);

                // Downsampled to 8-bit; choose 8-bit formats
                if (channels == 1)
                {
                    imageBuffer.format = Data::PixelFormat::Gray8;
                }
                else if (channels == 2)
                {
                    imageBuffer.format = Data::PixelFormat::GrayAlpha8;
                }
                else if (channels == 3)
                {
                    imageBuffer.format = Data::PixelFormat::RGB8;
                }
                else if (channels == 4)
                {
                    imageBuffer.format = Data::PixelFormat::RGBA8;
                }
                imageBuffer.stride = static_cast<int>(static_cast<usize>(ih.width) * static_cast<usize>(channels));
                pixels = std::move(planar8);
            }
        }
        else
        {
            // Non-interlaced
            unfilterScanlines(raw.asMutablePointer(), ih.width, ih.height, std::max(1u, ((bitsPerSample * channels) + 7u) / 8u), strideBytes);
            {
                usize const bytesPerSample = (bitsPerSample + 7) / 8;
                if (indexed)
                {
                    imageBuffer.stride = static_cast<int>(ih.width);
                }
                else
                {
                    imageBuffer.stride = static_cast<int>(static_cast<usize>(ih.width) * static_cast<usize>(channels) * bytesPerSample);
                }
            }

            if (indexed)
            {
                imageBuffer.format = Data::PixelFormat::Indexed8;
                imageBuffer.palette = std::move(palette);

                if (!trns.isEmpty() && imageBuffer.palette.hasValue())
                {
                    for (usize i = 0; i < imageBuffer.palette.getValue().data.getCount() / 4 && i < trns.getCount(); ++i)
                    {
                        imageBuffer.palette.getValue().data[i * 4 + 3] = trns[i];
                    }
                }

                pixels.resize(static_cast<usize>(ih.width) * static_cast<usize>(ih.height));
                // Extract indices from raw (filter byte + packed bits if < 8)
                if (bitsPerSample == 8)
                {
                    for (uint32 y = 0; y < ih.height; ++y)
                    {
                        std::memcpy(pixels.asMutablePointer() + static_cast<usize>(y) * ih.width,
                                    raw.asMutablePointer() + static_cast<usize>(y) * strideBytes + 1,
                                    ih.width);
                    }
                }
                else
                {
                    // Expand packed indices (1,2,4 bpp)
                    for (uint32 y = 0; y < ih.height; ++y)
                    {
                        uint8 const* src = raw.asMutablePointer() + static_cast<usize>(y) * strideBytes + 1;
                        uint8* dst = pixels.asMutablePointer() + static_cast<usize>(y) * ih.width;

                        if (bitsPerSample == 4)
                        {
                            for (uint32 x = 0; x < ih.width; x += 2)
                            {
                                uint8 v = *src++;
                                dst[x + 0] = static_cast<uint8>(v >> 4);
                                if (x + 1 < ih.width)
                                    dst[x + 1] = static_cast<uint8>(v & 0x0F);
                            }
                        }
                        else if (bitsPerSample == 2)
                        {
                            for (uint32 x = 0; x < ih.width; x += 4)
                            {
                                uint8 v = *src++;
                                for (uint32 k = 0; k < 4 && x + k < ih.width; ++k)
                                {
                                    dst[x + k] = static_cast<uint8>((v >> (6 - 2 * k)) & 0x03);
                                }
                            }
                        }
                        else if (bitsPerSample == 1)
                        {
                            for (uint32 x = 0; x < ih.width; x += 8)
                            {
                                uint8 v = *src++;
                                for (uint32 k = 0; k < 8 && x + k < ih.width; ++k)
                                {
                                    dst[x + k] = static_cast<uint8>((v >> (7 - k)) & 0x01);
                                }
                            }
                        }
                    }
                }
            }
            else
            {
                bool const hasAlpha = (colorType == static_cast<uint8>(ColorType::RGBA) || colorType == static_cast<uint8>(ColorType::GrayscaleAlpha));
                if (channels == 1 && bitsPerSample == 8)
                {
                    imageBuffer.format = Data::PixelFormat::Gray8;
                }
                else if (channels == 1 && bitsPerSample == 16)
                {
                    imageBuffer.format = Data::PixelFormat::Gray16;
                }
                else if (channels == 2 && bitsPerSample == 8)
                {
                    imageBuffer.format = Data::PixelFormat::GrayAlpha8;
                }
                else if (channels == 2 && bitsPerSample == 16)
                {
                    imageBuffer.format = Data::PixelFormat::GrayAlpha16;
                }
                else if (channels == 3 && bitsPerSample == 8)
                {
                    imageBuffer.format = Data::PixelFormat::RGB8;
                }
                else if (channels == 3 && bitsPerSample == 16)
                {
                    imageBuffer.format = Data::PixelFormat::RGB16;
                }
                else if (channels == 4 && bitsPerSample == 8)
                {
                    imageBuffer.format = Data::PixelFormat::RGBA8;
                }
                else if (channels == 4 && bitsPerSample == 16)
                {
                    imageBuffer.format = Data::PixelFormat::RGBA16;
                }
                else
                {
                    return makeError(Data::DecoderError::InvalidData);
                }

                usize const bytesPerSample = (bitsPerSample + 7) / 8;
                usize const rowBytesNoFilter = static_cast<usize>(ih.width) * static_cast<usize>(channels) * bytesPerSample;
                pixels.resize(static_cast<usize>(ih.height) * rowBytesNoFilter);
                for (uint32 y = 0; y < ih.height; ++y)
                {
                    std::memcpy(pixels.asMutablePointer() + static_cast<usize>(y) * rowBytesNoFilter,
                                raw.asMutablePointer() + static_cast<usize>(y) * strideBytes + 1,
                                rowBytesNoFilter);
                }

                if (!trns.isEmpty() && !hasAlpha)
                {
                    // tRNS for non-paletted images converts format to have alpha; handled when expanding to RGBA paths
                }
            }
        }

        if (hasAcTL)
        {
            Vector<FrameData> frames;
            frames.reserve(8);
            bool seenFirstIdat = false;
            FrameData* current = nullptr;

            for (auto const& chunk : chunks)
            {
                uint8 const* t = chunk.type;
                uint8 const* d = chunk.data.asPointer();
                uint32 const clen = static_cast<uint32>(chunk.data.getCount());

                bool const isIEND = (t[0] == 'I' && t[1] == 'E' && t[2] == 'N' && t[3] == 'D');
                bool const isIDAT = (t[0] == 'I' && t[1] == 'D' && t[2] == 'A' && t[3] == 'T');
                bool const isfcTL = (t[0] == 'f' && t[1] == 'c' && t[2] == 'T' && t[3] == 'L');
                bool const isfdAT = (t[0] == 'f' && t[1] == 'd' && t[2] == 'A' && t[3] == 'T');

                if (isfcTL && clen >= 26)
                {
                    FrameData f;
                    f.hasControl = true;
                    f.control.sequence = readBeU32(d + 0);
                    f.control.width = readBeU32(d + 4);
                    f.control.height = readBeU32(d + 8);
                    f.control.xOffset = readBeU32(d + 12);
                    f.control.yOffset = readBeU32(d + 16);
                    f.control.delayNum = static_cast<uint16>((d[20] << 8) | d[21]);
                    f.control.delayDen = static_cast<uint16>((d[22] << 8) | d[23]);
                    f.control.disposeOp = d[24];
                    f.control.blendOp = d[25];
                    frames.append(std::move(f));
                    current = &frames.back();
                }
                else if (isfdAT && clen >= 4)
                {
                    if (current == nullptr)
                    {
                        FrameData f;
                        f.hasControl = false;
                        frames.append(std::move(f));
                        current = &frames.back();
                    }
                    Vector<uint8> c;
                    c.insert(c.end(), d + 4, d + clen);
                    current->idatLikeChunks.append(std::move(c));
                }
                else if (isIDAT)
                {
                    if (!seenFirstIdat && current == nullptr)
                    {
                        FrameData f;
                        f.hasControl = false;
                        frames.append(std::move(f));
                        current = &frames.back();
                    }

                    if (current != nullptr)
                    {
                        Vector<uint8> c;
                        c.insert(c.end(), d, d + clen);
                        current->idatLikeChunks.append(std::move(c));
                    }
                    seenFirstIdat = true;
                }

                if (isIEND)
                {
                    break;
                }
            }

            Vector<uint8> pixels;
            pixels.resize(static_cast<usize>(ih.width) * static_cast<usize>(ih.height) * 4u, 0);
            Vector<uint8> prevCanvas;
            prevCanvas.resize(pixels.getCount(), 0);

            image = Mosaic::makeUnique<Data::Image>();
            if (playCount != 0)
            {
                image->loopCount = Ark::Option<int>{static_cast<int>(playCount)};
            }

            // Start from first frame with fcTL; per spec default image before first fcTL not part of animation unless referenced
            usize startIdx = 0;
            while (startIdx < frames.getCount() && !frames[startIdx].hasControl)
            {
                startIdx++;
            }

            for (usize fi = startIdx; fi < frames.getCount(); ++fi)
            {
                FrameData const& fr = frames[fi];
                uint32 const fw = fr.hasControl ? fr.control.width : ih.width;
                uint32 const fh = fr.hasControl ? fr.control.height : ih.height;
                Vector<uint8> combined;
                for (auto const& ch : fr.idatLikeChunks)
                {
                    combined.insert(combined.end(), ch.begin(), ch.end());
                }

                uint32 const frameChannels = channels;
                uint32 const frameBitsPerPixel = bitsPerSample * frameChannels;
                uint32 const frameStrideBytes = 1 + static_cast<uint32>(((static_cast<uint64>(fw) * frameBitsPerPixel) + 7ull) / 8ull);
                uint64 const frameRawSize = static_cast<uint64>(frameStrideBytes) * static_cast<uint64>(fh);
                Vector<uint8> frameRaw;
                frameRaw.resize(static_cast<usize>(frameRawSize));
                usize frameActual = 0;
                Ark::Compression::DeflateParams fp{
                    .input = combined.asMutablePointer(),
                    .inputSize = combined.getCount(),
                    .output = frameRaw.asMutablePointer(),
                    .outputCapacity = frameRaw.getCount(),
                    .outputSize = &frameActual,
                    .rawDeflate = false,
                };

                if (!Ark::Compression::deflateDecompress(fp) || frameActual != frameRaw.getCount())
                {
                    continue;
                }
                unfilterScanlines(frameRaw.asMutablePointer(), fw, fh, std::max(1u, frameBitsPerPixel / 8u), frameStrideBytes);

                Vector<uint8> frameRgba;
                if (indexed)
                {
                    // Expand indices from frameRaw to indices buffer
                    Vector<uint8> indices;
                    indices.resize(static_cast<usize>(fw) * static_cast<usize>(fh));

                    if (bitsPerSample == 8)
                    {
                        for (uint32 y = 0; y < fh; ++y)
                        {
                            std::memcpy(indices.asMutablePointer() + static_cast<usize>(y) * fw,
                                        frameRaw.asMutablePointer() + static_cast<usize>(y) * frameStrideBytes + 1,
                                        fw);
                        }
                    }
                    else
                    {
                        for (uint32 y = 0; y < fh; ++y)
                        {
                            uint8 const* s = frameRaw.asMutablePointer() + static_cast<usize>(y) * frameStrideBytes + 1;
                            uint8* dst = indices.asMutablePointer() + static_cast<usize>(y) * fw;

                            if (bitsPerSample == 4)
                            {
                                for (uint32 x = 0; x < fw; x += 2)
                                {
                                    uint8 v = *s++;
                                    dst[x + 0] = static_cast<uint8>(v >> 4);
                                    if (x + 1 < fw)
                                        dst[x + 1] = static_cast<uint8>(v & 0x0F);
                                }
                            }
                            else if (bitsPerSample == 2)
                            {
                                for (uint32 x = 0; x < fw; x += 4)
                                {
                                    uint8 v = *s++;
                                    for (uint32 k = 0; k < 4 && x + k < fw; ++k)
                                    {
                                        dst[x + k] = static_cast<uint8>((v >> (6 - 2 * k)) & 0x03);
                                    }
                                }
                            }
                            else if (bitsPerSample == 1)
                            {
                                for (uint32 x = 0; x < fw; x += 8)
                                {
                                    uint8 v = *s++;
                                    for (uint32 k = 0; k < 8 && x + k < fw; ++k)
                                    {
                                        dst[x + k] = static_cast<uint8>((v >> (7 - k)) & 0x01);
                                    }
                                }
                            }
                        }
                    }
                    expandToRgba(indices.asMutablePointer(), fw, fh, static_cast<uint8>(ColorType::Palette), bitsPerSample, 1, imageBuffer.palette, trns, frameRgba);
                }
                else
                {
                    usize const bps = (bitsPerSample + 7u) / 8u;
                    usize const rowBytesNoFilter = static_cast<usize>(fw) * static_cast<usize>(frameChannels) * bps;
                    Vector<uint8> planar;
                    planar.resize(static_cast<usize>(fh) * rowBytesNoFilter);

                    for (uint32 y = 0; y < fh; ++y)
                    {
                        std::memcpy(planar.asMutablePointer() + static_cast<usize>(y) * rowBytesNoFilter,
                                    frameRaw.asPointer() + static_cast<usize>(y) * frameStrideBytes + 1,
                                    rowBytesNoFilter);
                    }
                    expandToRgba(planar.asMutablePointer(), fw, fh, colorType, bitsPerSample, frameChannels, imageBuffer.palette, trns, frameRgba);
                }

                if (fr.hasControl && fr.control.disposeOp == 2)
                {
                    std::memcpy(prevCanvas.asMutablePointer(), pixels.asPointer(), pixels.getCount());
                }

                if (fr.hasControl && fr.control.blendOp == 0)
                {
                    clearRect(pixels.asMutablePointer(), fw, fh, static_cast<uint32>(ih.width) * 4u, fr.control.xOffset, fr.control.yOffset);
                    blitSource(pixels.asMutablePointer(), frameRgba.asPointer(), fw, fh, static_cast<uint32>(ih.width) * 4u, fw * 4u, fr.control.xOffset, fr.control.yOffset);
                }
                else
                {
                    uint32 const xOff = fr.hasControl ? fr.control.xOffset : 0;
                    uint32 const yOff = fr.hasControl ? fr.control.yOffset : 0;
                    alphaBlitOver(pixels.asMutablePointer(), frameRgba.asPointer(), fw, fh, static_cast<uint32>(ih.width) * 4u, fw * 4u, xOff, yOff);
                }

                Data::ImageFrame imageFrame;
                imageFrame.image.width = static_cast<int>(ih.width);
                imageFrame.image.height = static_cast<int>(ih.height);
                imageFrame.image.channels = 4;
                imageFrame.image.bitDepth = 8;
                imageFrame.image.format = Data::PixelFormat::RGBA8;
                imageFrame.image.stride = static_cast<int>(static_cast<uint32>(ih.width) * 4u);

                if (fr.hasControl)
                {
                    imageFrame.durationMs = Ark::Option<int>{clampDelayMs(fr.control.delayNum, fr.control.delayDen)};
                }

                image->frames.append(std::move(imageFrame));
                imagePixels.append(pixels);

                if (fr.hasControl)
                {
                    if (fr.control.disposeOp == 1)
                    {
                        clearRect(pixels.asMutablePointer(), fw, fh, static_cast<uint32>(ih.width) * 4u, fr.control.xOffset, fr.control.yOffset);
                    }
                    else if (fr.control.disposeOp == 2)
                    {
                        std::memcpy(pixels.asMutablePointer(), prevCanvas.asMutablePointer(), pixels.getCount());
                    }
                }
            }

            if (image->frames.isEmpty())
            {
                Data::ImageFrame imageFrame;
                imageFrame.image = std::move(imageBuffer);
                image->frames.append(std::move(imageFrame));
            }
        }
        else
        {
            image = Mosaic::makeUnique<Data::Image>();
            Data::ImageFrame imageFrame;
            imageFrame.image = std::move(imageBuffer);
            image->frames.append(std::move(imageFrame));
            this->imagePixels.append(std::move(pixels));
        }

        return makeSuccess<Data::DecoderError>();
    }

    Result<Data::FrameBuffer, Data::DecoderError> PngImageDecoder::getFrameBuffer(int frameIndex) const
    {
        if (image == nullptr || frameIndex < 0 || static_cast<usize>(frameIndex) >= image->frames.getCount())
        {
            return Data::DecoderError::InvalidData;
        }

        auto const& imageBuffer = image->frames[static_cast<usize>(frameIndex)].image;
        Data::FrameBuffer frameBuffer;
        frameBuffer.width = imageBuffer.width;
        frameBuffer.height = imageBuffer.height;
        frameBuffer.stride = imageBuffer.stride;
        frameBuffer.format = imageBuffer.format;
        frameBuffer.data = imagePixels[frameIndex].asPointer();
        return frameBuffer;
    }
}
