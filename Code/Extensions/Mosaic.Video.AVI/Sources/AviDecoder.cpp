#include "AviDecoder.hpp"

#include "Mosaic/Builtins/Data/Video.hpp"
#include "Ark/Collections/ByteOrder.hpp"
#include "Mosaic/Storage/Stream.hpp"

#include "AviStructures.hpp"
#include "BmpDib.hpp"
#include "Riff.hpp"

namespace Mosaic::Avi
{
    namespace
    {
        inline bool isRiffAvi(Stream& s)
        {
            Riff::Chunk riff = {};
            if (Riff::readChunkHeader(s, 0, riff) == false)
            {
                return false;
            }

            if (riff.id != static_cast<uint32>(Riff::FourCc::Riff))
            {
                return false;
            }

            return riff.hasType && (riff.type == static_cast<uint32>(Avi::FourCc::Avi));
        }
    }


    ErrorResult<Data::DecoderError> AviDecoder::decode()
    {
        auto& source = getSource();
        if (source.stream == nullptr || source.stream->canRead() == false)
        {
            return Data::DecoderError::InvalidData;
        }

        Riff::Chunk riff = {};
        if (!Riff::readChunkHeader(*source.stream, 0, riff))
        {
            return Data::DecoderError::InvalidData;
        }

        if (riff.id != static_cast<uint32>(Riff::FourCc::Riff) || (riff.type != static_cast<uint32>(Avi::FourCc::Avi) && riff.type != static_cast<uint32>(Avi::FourCc::Avix)))
        {
            return Data::DecoderError::UnsupportedFormat;
        }

        int64 const listStart = riff.dataOffset;
        int64 const listEnd = riff.dataOffset + static_cast<int64>(riff.size);

        Data::Video info;
        bool gotVideoStream = false;
        uint32 biCompression = 0; // 0 = BI_RGB, 3 = BI_BITFIELDS
        int biBitCount = 0;
        uint32 redMask = 0;
        uint32 greenMask = 0;
        uint32 blueMask = 0;
        uint32 alphaMask = 0;

        // Find 'LIST hdrl'
        Riff::Chunk list = {};
        int64 cursor = listStart;
        while (cursor + 12 <= listEnd)
        {
            if (!Riff::readChunkHeader(*source.stream, cursor, list))
            {
                break;
            }

            if (list.id == static_cast<uint32>(Riff::FourCc::List))
            {
                uint8 tp[4] = {};
                if (source.stream->seek(list.dataOffset, StreamSeekOrigin::Begin) &&
                    source.stream->read(tp, 4) == 4)
                {
                    uint32 type = Ark::ByteSwap::loadUInt32LE(Ark::Collections::Slice<uint8 const>(tp));

                    if (type == static_cast<uint32>(Avi::FourCc::Hdrl))
                    {
                        // Parse avih
                        Riff::Chunk avih = {};
                        if (Riff::findChunk(*source.stream, static_cast<uint32>(Avi::FourCc::Avih), list.dataOffset + static_cast<int64>(Riff::fourCCSize), list.dataOffset + static_cast<int64>(list.size), avih))
                        {
                            Vector<uint8> h;

                            if (Riff::readChunkData(*source.stream, avih, h) >= sizeof(Avi::MainAviHeader))
                            {
                                auto const* mh = reinterpret_cast<Avi::MainAviHeader const*>(h.asPointer());
                                info.width = static_cast<int>(mh->width);
                                info.height = static_cast<int>(mh->height);
                                info.fps = (mh->microSecPerFrame > 0) ? (1000000.0 / static_cast<double>(mh->microSecPerFrame)) : 0.0;
                            }
                        }

                        // Parse first stream in 'LIST strl'
                        Riff::Chunk strl = {};
                        if (Riff::findChunk(*source.stream, static_cast<uint32>(Riff::FourCc::List), list.dataOffset, list.dataOffset + static_cast<int64>(list.size), strl))
                        {
                            uint8 st[sizeof(uint32)] = {};

                            if (source.stream->seek(strl.dataOffset, StreamSeekOrigin::Begin) &&
                                source.stream->read(st, sizeof(st)) == sizeof(st))
                            {
                                uint32 stType = Ark::ByteSwap::loadUInt32LE(Ark::Collections::Slice<uint8 const>(st));
                                if (stType == static_cast<uint32>(Avi::FourCc::Strl))
                                {
                                    Riff::Chunk strh = {};
                                    if (Riff::findChunk(*source.stream, static_cast<uint32>(Avi::FourCc::Strh), strl.dataOffset + static_cast<int64>(Riff::fourCCSize), strl.dataOffset + static_cast<int64>(strl.size), strh))
                                    {
                                        Vector<uint8> sh;
                                        if (Riff::readChunkData(*source.stream, strh, sh) >= sizeof(Avi::AviStreamHeader))
                                        {
                                            auto const* ah = reinterpret_cast<Avi::AviStreamHeader const*>(sh.asPointer());
                                            if (ah->fccType == static_cast<uint32>(Avi::FourCc::Vids))
                                            {
                                                gotVideoStream = true;
                                            }
                                            else if (ah->fccType == static_cast<uint32>(Avi::FourCc::Auds))
                                            {
                                                info.hasAudio = true;
                                            }
                                        }
                                    }
                                    Riff::Chunk strf = {};
                                    if (Riff::findChunk(*source.stream, static_cast<uint32>(Avi::FourCc::Strf), strl.dataOffset + static_cast<int64>(Riff::fourCCSize), strl.dataOffset + static_cast<int64>(strl.size), strf))
                                    {
                                        Vector<uint8> sf;
                                        if (Riff::readChunkData(*source.stream, strf, sf) >= sizeof(Avi::BitmapInfoHeader))
                                        {
                                            auto const* bih = reinterpret_cast<Avi::BitmapInfoHeader const*>(sf.asPointer());
                                            biBitCount = bih->bitCount;
                                            biCompression = bih->compression;
                                            // Masks may follow BITMAPINFOHEADER when BI_BITFIELDS
                                            if (biCompression == 3u)
                                            {
                                                if (sf.getCount() >= static_cast<size_t>(52))
                                                {
                                                    Ark::Collections::Slice<uint8 const> const sfBytes(sf.asPointer(), sf.getCount());
                                                    redMask = Ark::ByteSwap::loadUInt32LE(sfBytes.subslice(40));
                                                    greenMask = Ark::ByteSwap::loadUInt32LE(sfBytes.subslice(44));
                                                    blueMask = Ark::ByteSwap::loadUInt32LE(sfBytes.subslice(48));
                                                    if (sf.getCount() >= static_cast<size_t>(56))
                                                    {
                                                        alphaMask = Ark::ByteSwap::loadUInt32LE(sfBytes.subslice(52));
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                        break;
                    }
                }
            }

            int64 const chunkTotal = (list.dataOffset - cursor) + static_cast<int64>(list.size);
            int64 const padded = (chunkTotal % 2 == 0) ? chunkTotal : (chunkTotal + 1);
            cursor += padded;
        }

        if (!gotVideoStream || info.width <= 0 || info.height <= 0)
        {
            return Data::DecoderError::InvalidData;
        }

        video = info;
        Data::Video* videoPtr = &video;

        // Try to locate 'LIST movi' and decode first few uncompressed frames when BI_RGB
        if ((biCompression == 0 || biCompression == 3) && videoPtr->width > 0 && videoPtr->height > 0 && (biBitCount == 16 || biBitCount == 24 || biBitCount == 32))
        {
            Riff::Chunk movi = {};
            if (Riff::findChunk(*source.stream, static_cast<uint32>(Riff::FourCc::List), listStart, listEnd, movi))
            {
                uint8 tp[4] = {};
                if (source.stream->seek(movi.dataOffset, StreamSeekOrigin::Begin) &&
                    source.stream->read(tp, 4) == 4 &&
                    Ark::ByteSwap::loadUInt32LE(Ark::Collections::Slice<uint8 const>(tp)) == static_cast<uint32>(Avi::FourCc::Movi))
                {
                    int maxFrames = 3;
                    int decoded = 0;

                    // Prefer idx1
                    Riff::Chunk idx1 = {};
                    bool usedIndex = false;

                    if (Riff::findChunk(*source.stream, static_cast<uint32>(Avi::FourCc::Idx1), listStart, listEnd, idx1))
                    {
                        Vector<uint8> idata;
                        if (Riff::readChunkData(*source.stream, idx1, idata) >= sizeof(Avi::AviOldIndexEntry))
                        {
                            usedIndex = true;
                            size_t const entryCount = idata.getCount() / sizeof(Avi::AviOldIndexEntry);

                            Ark::Collections::Slice<uint8 const> const indexBytes(idata.asPointer(), idata.getCount());

                            for (size_t i = 0; i < entryCount && decoded < maxFrames; ++i)
                            {
                                size_t const off = i * sizeof(Avi::AviOldIndexEntry);
                                uint32 chunkId = Ark::ByteSwap::loadUInt32LE(indexBytes.subslice(off + 0));
                                uint32 offset = Ark::ByteSwap::loadUInt32LE(indexBytes.subslice(off + 8));
                                uint32 size = Ark::ByteSwap::loadUInt32LE(indexBytes.subslice(off + 12));

                                char d = static_cast<char>((chunkId >> 24) & 0xFF);
                                char c2 = static_cast<char>((chunkId >> 16) & 0xFF);

                                if (d == 'b' && c2 == 'd')
                                {
                                    int64 absolute = movi.dataOffset + 4 + static_cast<int64>(offset);
                                    Vector<uint8> frame;
                                    frame.resize(size);

                                    if (source.stream->seek(absolute, StreamSeekOrigin::Begin) &&
                                        source.stream->read(frame.asMutablePointer(), frame.getCount()) == frame.getCount())
                                    {
                                        Vector<uint8> dib;
                                        auto ptr = dib.asMutablePointer();

                                        if (biCompression == 3u)
                                        {
                                            usize headerSize = (alphaMask != 0u) ? 56u : 52u;
                                            dib.resize(static_cast<size_t>(headerSize) + static_cast<size_t>(frame.getCount()));

                                            uint32 hs = static_cast<uint32>(headerSize);
                                            std::memcpy(ptr + 0, &hs, 4);
                                            std::memcpy(ptr + 4, &videoPtr->width, 4);
                                            std::memcpy(ptr + 8, &videoPtr->height, 4);
                                            uint16 planes = 1;
                                            std::memcpy(ptr + 12, &planes, 2);
                                            uint16 bpp = static_cast<uint16>(biBitCount);
                                            std::memcpy(ptr + 14, &bpp, 2);
                                            uint32 comp = 3u;
                                            std::memcpy(ptr + 16, &comp, 4);
                                            uint32 imageBufferSize = static_cast<uint32>(frame.getCount());
                                            std::memcpy(ptr + 20, &imageBufferSize, 4);
                                            std::memcpy(ptr + 40, &redMask, 4);
                                            std::memcpy(ptr + 44, &greenMask, 4);
                                            std::memcpy(ptr + 48, &blueMask, 4);

                                            if (alphaMask != 0 && headerSize >= 56u)
                                            {
                                                std::memcpy(ptr + 52, &alphaMask, 4);
                                            }

                                            std::memcpy(ptr + static_cast<size_t>(headerSize), frame.asPointer(), frame.getCount());
                                        }
                                        else
                                        {
                                            usize headerSize = 40u;
                                            dib.resize(static_cast<size_t>(headerSize) + static_cast<size_t>(frame.getCount()));
                                            auto ptr = dib.asMutablePointer();

                                            uint32 hs = static_cast<uint32>(headerSize);
                                            std::memcpy(ptr + 0, &hs, 4);
                                            std::memcpy(ptr + 4, &videoPtr->width, 4);
                                            std::memcpy(ptr + 8, &videoPtr->height, 4);
                                            uint16 planes = 1;
                                            std::memcpy(ptr + 12, &planes, 2);
                                            uint16 bpp = static_cast<uint16>(biBitCount);
                                            std::memcpy(ptr + 14, &bpp, 2);
                                            uint32 comp = 0u;
                                            std::memcpy(ptr + 16, &comp, 4);
                                            uint32 imageBufferSize = static_cast<uint32>(frame.getCount());
                                            std::memcpy(ptr + 20, &imageBufferSize, 4);
                                            std::memcpy(ptr + static_cast<size_t>(headerSize), frame.asPointer(), frame.getCount());
                                        }

                                        Bmp::BmpDibResult bmp = Bmp::decodeBmpDib(dib.asPointer(), dib.getCount());
                                        if (bmp.success)
                                        {
                                            Data::VideoFrame vf;
                                            vf.image = {};
                                            vf.image.frames.append(Data::ImageFrame{.image = std::move(bmp.image)});
                                            videoPtr->previewFrames.append(std::move(vf));

                                            ++decoded;
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // Fallback: scan movi if needed
                    if (!usedIndex && decoded < maxFrames)
                    {
                        Riff::enumerateChildren(
                            *source.stream,
                            movi,
                            [&](Riff::Chunk const& ch)
                            {
                                if (decoded >= maxFrames)
                                {
                                    return false;
                                }

                                if (!ch.hasType)
                                {
                                    uint32 id = ch.id;
                                    char d = static_cast<char>((id >> 24) & 0xFF);

                                    if (d == 'b')
                                    {
                                        Vector<uint8> frame;
                                        size_t const minSize = static_cast<size_t>(videoPtr->width) * static_cast<size_t>(videoPtr->height) * static_cast<size_t>(biBitCount / 8);

                                        if (Riff::readChunkData(*source.stream, ch, frame) >= minSize)
                                        {
                                            Vector<uint8> dib;
                                            if (biCompression == 3u)
                                            {
                                                usize headerSize = (alphaMask != 0u) ? 56u : 52u;
                                                dib.resize(static_cast<size_t>(headerSize) + static_cast<size_t>(frame.getCount()));
                                                auto ptr = dib.asMutablePointer();

                                                uint32 hs = static_cast<uint32>(headerSize);
                                                std::memcpy(ptr + 0, &hs, 4);
                                                std::memcpy(ptr + 4, &videoPtr->width, 4);
                                                std::memcpy(ptr + 8, &videoPtr->height, 4);
                                                uint16 planes = 1;
                                                std::memcpy(ptr + 12, &planes, 2);
                                                uint16 bpp = static_cast<uint16>(biBitCount);
                                                std::memcpy(ptr + 14, &bpp, 2);
                                                uint32 comp = 3u;
                                                std::memcpy(ptr + 16, &comp, 4);
                                                uint32 imageBufferSize = static_cast<uint32>(frame.getCount());
                                                std::memcpy(ptr + 20, &imageBufferSize, 4);
                                                std::memcpy(ptr + 40, &redMask, 4);
                                                std::memcpy(ptr + 44, &greenMask, 4);
                                                std::memcpy(ptr + 48, &blueMask, 4);

                                                if (alphaMask != 0 && headerSize >= 56u)
                                                {
                                                    std::memcpy(ptr + 52, &alphaMask, 4);
                                                }

                                                std::memcpy(ptr + static_cast<size_t>(headerSize), frame.asPointer(), frame.getCount());
                                            }
                                            else
                                            {
                                                usize headerSize = 40u;
                                                dib.resize(static_cast<size_t>(headerSize) + static_cast<size_t>(frame.getCount()));
                                                auto ptr = dib.asMutablePointer();

                                                uint32 hs = static_cast<uint32>(headerSize);
                                                std::memcpy(ptr + 0, &hs, 4);
                                                std::memcpy(ptr + 4, &videoPtr->width, 4);
                                                std::memcpy(ptr + 8, &videoPtr->height, 4);
                                                uint16 planes = 1;
                                                std::memcpy(ptr + 12, &planes, 2);
                                                uint16 bpp = static_cast<uint16>(biBitCount);
                                                std::memcpy(ptr + 14, &bpp, 2);
                                                uint32 comp = 0u;
                                                std::memcpy(ptr + 16, &comp, 4);
                                                uint32 imageBufferSize = static_cast<uint32>(frame.getCount());
                                                std::memcpy(ptr + 20, &imageBufferSize, 4);
                                                std::memcpy(ptr + static_cast<size_t>(headerSize), frame.asPointer(), frame.getCount());
                                            }

                                            Bmp::BmpDibResult bmp = Bmp::decodeBmpDib(dib.asPointer(), dib.getCount());
                                            if (bmp.success)
                                            {
                                                Data::VideoFrame vf;
                                                vf.image = {};
                                                vf.image.frames.append(Data::ImageFrame{.image = std::move(bmp.image)});
                                                videoPtr->previewFrames.append(std::move(vf));

                                                ++decoded;
                                                if (decoded >= maxFrames)
                                                {
                                                    return false;
                                                }
                                            }
                                        }
                                    }
                                }
                                return true;
                            });
                    }
                }
            }
        }

        return makeSuccess<Data::DecoderError>();
    }
}
