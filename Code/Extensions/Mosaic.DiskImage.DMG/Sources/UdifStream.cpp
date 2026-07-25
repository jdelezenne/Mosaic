#include "UdifStream.hpp"
#include "DmgStructures.hpp"
#include "Ark/Compression/Deflate.hpp"
#include "Mosaic/Core/Foundation.hpp"

#include <algorithm>

namespace Mosaic
{
    UdifStream::UdifStream(std::shared_ptr<Stream> baseStream)
        : base(std::move(baseStream))
    {
    }

    std::shared_ptr<Stream> UdifStream::createIfSupported(std::shared_ptr<Stream> const& baseStream)
    {
        if (baseStream == nullptr)
        {
            return nullptr;
        }
        auto out = std::make_shared<UdifStream>(baseStream);
        if (!out->readBlkxFromTail())
        {
            return nullptr;
        }
        return out;
    }

    bool UdifStream::canRead() const
    {
        return true;
    }
    bool UdifStream::canWrite() const
    {
        return false;
    }
    bool UdifStream::canSeek() const
    {
        return true;
    }

    usize UdifStream::read(void* buffer, usize size)
    {
        if (position >= static_cast<int64>(totalLength) || size == 0)
        {
            return 0;
        }

        uint64 toRead = std::min<uint64>(static_cast<uint64>(size), totalLength - static_cast<uint64>(position));
        Vector<uint8> tmp;
        if (!readAll(tmp, static_cast<uint64>(position), toRead))
        {
            return 0;
        }
        std::memcpy(buffer, tmp.asPointer(), tmp.getCount());
        position += static_cast<int64>(tmp.getCount());
        return static_cast<usize>(tmp.getCount());
    }

    usize UdifStream::write(void const* /*buffer*/, usize /*size*/)
    {
        return 0;
    }

    bool UdifStream::seek(int64 offset, StreamSeekOrigin origin)
    {
        int64 basePos = 0;
        if (origin == StreamSeekOrigin::Begin)
        {
            basePos = 0;
        }
        else if (origin == StreamSeekOrigin::Current)
        {
            basePos = position;
        }
        else if (origin == StreamSeekOrigin::End)
        {
            basePos = static_cast<int64>(totalLength);
        }
        int64 newPos = basePos + offset;
        if (newPos < 0)
        {
            newPos = 0;
        }

        if (newPos > static_cast<int64>(totalLength))
        {
            newPos = static_cast<int64>(totalLength);
        }
        position = newPos;
        return true;
    }

    int64 UdifStream::getPosition() const
    {
        return position;
    }
    int64 UdifStream::getLength() const
    {
        return static_cast<int64>(totalLength);
    }
    void UdifStream::flush()
    {
    }

    bool UdifStream::readAll(Vector<uint8>& out, uint64 offset, uint64 size)
    {
        out.removeAll();
        if (size == 0)
        {
            return true;
        }
        out.reserve(static_cast<usize>(size));
        uint64 remaining = size;
        uint64 cur = offset;
        for (auto const& c : chunks)
        {
            uint64 cEnd = c.outOffset + c.outLength;
            if (cur >= cEnd)
            {
                continue;
            }

            if (cur + remaining <= c.outOffset)
            {
                break;
            }
            uint64 segStart = std::max<uint64>(cur, c.outOffset);
            uint64 segEnd = std::min<uint64>(cEnd, offset + size);
            uint64 segLen = segEnd - segStart;
            if (segLen == 0)
            {
                continue;
            }

            Vector<uint8> chunkData;
            switch (static_cast<DiskImage::Udif::ChunkType>(c.type))
            {
                case DiskImage::Udif::ChunkType::Zlib:
                {
                    if (!base->seek(static_cast<int64>(c.compOffset), StreamSeekOrigin::Begin))
                    {
                        return false;
                    }
                    Vector<uint8> comp(static_cast<size_t>(c.compLength));

                    if (base->read(comp.asMutablePointer(), comp.getCount()) != comp.getCount())
                    {
                        return false;
                    }
                    Vector<uint8> decomp(static_cast<size_t>(c.outLength));
                    usize written = 0;
                    Ark::Compression::DeflateParams p{comp.asPointer(), comp.getCount(), decomp.asMutablePointer(), decomp.getCount(), &written, false};

                    if (!Ark::Compression::deflateDecompress(p))
                    {
                        return false;
                    }
                    decomp.resize(static_cast<size_t>(written));
                    chunkData.swap(decomp);
                    break;
                }

                case DiskImage::Udif::ChunkType::Raw:
                {
                    if (!base->seek(static_cast<int64>(c.compOffset), StreamSeekOrigin::Begin))
                    {
                        return false;
                    }
                    chunkData.resize(static_cast<size_t>(c.outLength));

                    if (base->read(chunkData.asMutablePointer(), chunkData.getCount()) != chunkData.getCount())
                    {
                        return false;
                    }
                    break;
                }

                case DiskImage::Udif::ChunkType::Zero:
                default:
                {
                    chunkData.replaceAll(static_cast<size_t>(c.outLength), 0);
                    break;
                }
            }

            uint64 localOff = segStart - c.outOffset;
            uint64 localLen = segLen;
            if (localOff + localLen > chunkData.getCount())
            {
                localLen = chunkData.getCount() - localOff;
            }
            out.insert(
                out.end(),
                chunkData.begin() + static_cast<Vector<uint8>::difference_type>(localOff),
                chunkData.begin() + static_cast<Vector<uint8>::difference_type>(localLen + localOff));
            remaining -= localLen;
            cur += localLen;
            if (remaining == 0)
            {
                break;
            }
        }
        return remaining == 0;
    }

    bool UdifStream::readBlkxFromTail()
    {
        if (base == nullptr)
        {
            return false;
        }
        int64 len = base->getLength();
        if (len < 1024)
        {
            return false;
        }
        // Read last up to 1MB and look for XML plist with BLKX tables
        int64 const tail = std::min<int64>(len, static_cast<int64>(1024) * static_cast<int64>(1024));
        if (!base->seek(len - tail, StreamSeekOrigin::Begin))
        {
            return false;
        }
        Vector<uint8> buf(static_cast<size_t>(tail));
        if (base->read(buf.asMutablePointer(), buf.getCount()) != buf.getCount())
        {
            return false;
        }

        String s(reinterpret_cast<char const*>(buf.asPointer()), buf.getCount());
        size_t xmlStart = s.findLast("<?xml");
        if (xmlStart == String::InvalidIndex)
        {
            return false;
        }
        size_t xmlEnd = s.findFirst("</plist>", xmlStart);
        if (xmlEnd == String::InvalidIndex)
        {
            return false;
        }
        xmlEnd += String("</plist>").getCount();
        String xml = s.substring(xmlStart, xmlEnd - xmlStart);

        auto base64Value = [](char c) -> int
        {
            if (c >= 'A' && c <= 'Z')
            {
                return c - 'A';
            }

            if (c >= 'a' && c <= 'z')
            {
                return c - 'a' + 26;
            }

            if (c >= '0' && c <= '9')
            {
                return c - '0' + 52;
            }

            if (c == '+')
            {
                return 62;
            }

            if (c == '/')
            {
                return 63;
            }

            return -1;
        };
        auto base64Decode = [&](String const& in) -> Vector<uint8>
        {
            Vector<uint8> out;
            int val = 0;
            int valb = -8;

            for (unsigned char cc : in)
            {
                if (cc == '=')
                {
                    break;
                }
                int v = base64Value(static_cast<char>(cc));
                if (v < 0)
                {
                    continue;
                }
                val = (val << 6) | v;
                valb += 6;
                if (valb >= 0)
                {
                    out.append(static_cast<uint8>((val >> valb) & 0xFF));
                    valb -= 8;
                }
            }

            return out;
        };

        size_t pos = 0;
        Vector<Vector<uint8>> mishTables;
        while (true)
        {
            size_t d1 = xml.findFirst("<data>", pos);
            if (d1 == String::InvalidIndex)
            {
                break;
            }
            size_t d2 = xml.findFirst("</data>", d1);
            if (d2 == String::InvalidIndex)
            {
                break;
            }

            String b64 = xml.substring(d1 + 6, d2 - (d1 + 6));
            b64.removeRange(std::remove_if(b64.begin(), b64.end(), [](unsigned char ch)
                                           {
                                               return ch == '\n' || ch == '\r' || ch == '\t' || ch == ' ';
                                           }),
                            b64.end());
            auto bytes = base64Decode(b64);
            if (bytes.getCount() >= 4)
            {
                uint32 tag = (static_cast<uint32>(bytes[0]) << 24) | (static_cast<uint32>(bytes[1]) << 16) | (static_cast<uint32>(bytes[2]) << 8) |
                             (static_cast<uint32>(bytes[3]));
                if (tag == static_cast<uint32>(DiskImage::Udif::Tag::Mish))
                {
                    mishTables.appendMake(std::move(bytes));
                }
            }
            pos = d2 + 7;
        }

        if (mishTables.isEmpty())
        {
            return false;
        }

        for (auto const& mt : mishTables)
        {
            // Heuristic: skip header (~204 bytes), then 40-byte records (type + outOff + outLen + compOff + compLen)
            size_t ofs = mt.getCount() > 204 ? 204 : 32;
            while (ofs + 40 <= mt.getCount())
            {
                uint32 cType = (static_cast<uint32>(mt[ofs + 0]) << 24) | (static_cast<uint32>(mt[ofs + 1]) << 16) | (static_cast<uint32>(mt[ofs + 2]) << 8) |
                               (static_cast<uint32>(mt[ofs + 3]));
                uint64 outOff = 0;
                uint64 outLen = 0;
                uint64 compOff = 0;
                uint64 compLen = 0;
                for (int i = 0; i < 8; ++i)
                {
                    outOff = (outOff << 8) | mt[ofs + 8 + i];
                }
                for (int i = 0; i < 8; ++i)
                {
                    outLen = (outLen << 8) | mt[ofs + 16 + i];
                }
                for (int i = 0; i < 8; ++i)
                {
                    compOff = (compOff << 8) | mt[ofs + 24 + i];
                }
                for (int i = 0; i < 8; ++i)
                {
                    compLen = (compLen << 8) | mt[ofs + 32 + i];
                }
                if (outLen == 0 && compLen == 0)
                {
                    break;
                }
                Chunk ck;
                ck.type = cType;
                ck.outOffset = outOff * 512ull;
                ck.outLength = outLen * 512ull;
                ck.compOffset = compOff;
                ck.compLength = compLen;
                chunks.appendMake(ck);
                ofs += 40;
            }
        }

        for (auto const& c : chunks)
        {
            uint64 end = c.outOffset + c.outLength;
            if (end > totalLength)
            {
                totalLength = end;
            }
        }

        return !chunks.isEmpty();
    }

    bool UdifStream::buildMappingFromBlkxData(Vector<uint8> const& /*blkx*/)
    {
        return false;
    }
}
