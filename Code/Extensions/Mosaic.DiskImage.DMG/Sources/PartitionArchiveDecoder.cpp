#include "PartitionArchiveDecoder.hpp"

#include "Mosaic/Builtins/Data/Archive.hpp"
#include "Mosaic/Data/DataSource.hpp"
#include "Mosaic/Storage/SubStream.hpp"

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(PartitionArchiveDecoder)

    namespace
    {
        static uint16 be16(uint16 v)
        {
            return static_cast<uint16>((v >> 8) | (v << 8));
        }

        static uint32 be32(uint32 v)
        {
            return ((v & 0x000000FFu) << 24) | ((v & 0x0000FF00u) << 8) | ((v & 0x00FF0000u) >> 8) | ((v & 0xFF000000u) >> 24);
        }

        struct GptHeader
        {
            uint64 signature;
            uint32 revision;
            uint32 headerSize;
            uint32 headerCrc32;
            uint32 reserved;
            uint64 currentLba;
            uint64 backupLba;
            uint64 firstUsableLba;
            uint64 lastUsableLba;
            uint8 diskGuid[16];
            uint64 partitionEntryLba;
            uint32 numPartitionEntries;
            uint32 sizeofPartitionEntry;
            uint32 partitionArrayCrc32;
        };

        struct GptEntry
        {
            uint8 typeGuid[16];
            uint8 uniqueGuid[16];
            uint64 firstLba;
            uint64 lastLba;
            uint64 attrs;
            uint16 nameUtf16[72];
        };

        static bool isZeroGuid(uint8 const* g)
        {
            for (int i = 0; i < 16; ++i)
            {
                if (g[i] != 0)
                {
                    return false;
                }
            }

            return true;
        }

        static String toUtf8(uint16 const* u16, size_t maxChars)
        {
            String out;

            for (size_t i = 0; i < maxChars; ++i)
            {
                uint16 c = u16[i];
                if (c == 0)
                {
                    break;
                }
                if (c < 0x80)
                {
                    out.append(static_cast<char>(c));
                }
                else if (c < 0x800)
                {
                    out.append(static_cast<char>(0xC0 | ((c >> 6) & 0x1F)));
                    out.append(static_cast<char>(0x80 | (c & 0x3F)));
                }
                else
                {
                    out.append(static_cast<char>(0xE0 | ((c >> 12) & 0x0F)));
                    out.append(static_cast<char>(0x80 | ((c >> 6) & 0x3F)));
                    out.append(static_cast<char>(0x80 | (c & 0x3F)));
                }
            }

            return out;
        }

        struct ApmEntryRaw
        {
            uint16 sig;
            uint16 reserved;
            uint32 mapEntries;
            uint32 startBlock;
            uint32 blockCount;
            char name[32];
            char type[32];
            uint32 dataStart;
            uint32 dataCount;
            uint32 status;
            uint32 bootStart;
            uint32 bootSize;
            uint32 bootLoad;
            uint32 bootLoad2;
            uint32 bootEntry;
            uint32 bootEntry2;
            uint32 bootCksum;
            char processor[16];
            uint8 reserved2[376];
        };

        static Vector<Data::ArchiveEntry> readApm(Stream& s)
        {
            Vector<Data::ArchiveEntry> result;
            if (!s.seek(512, StreamSeekOrigin::Begin))
            {
                return result;
            }
            ApmEntryRaw first{};
            if (s.read(&first, sizeof(first)) != sizeof(first))
            {
                return result;
            }
            uint16 const sig = be16(first.sig);
            if (sig != 0x504Du)
            {
                return result;
            }
            uint32 total = be32(first.mapEntries);
            if (total == 0 || total > 4096)
            {
                total = 128;
            }

            if (!s.seek(512, StreamSeekOrigin::Begin))
            {
                return result;
            }
            for (uint32 i = 0; i < total; ++i)
            {
                ApmEntryRaw rec{};
                if (s.read(&rec, sizeof(rec)) != sizeof(rec))
                {
                    break;
                }
                if (be16(rec.sig) != 0x504Du)
                {
                    continue;
                }
                uint32 const blocks = be32(rec.blockCount);
                if (blocks == 0)
                {
                    continue;
                }
                String name;
                for (int k = 0; k < 32 && rec.name[k] != 0; ++k)
                {
                    name.append(rec.name[k]);
                }
                if (name.isEmpty())
                {
                    name = String("partition-") + StringUtilities::toString(i + 1);
                }
                String ptype;
                for (int k = 0; k < 32 && rec.type[k] != 0; ++k)
                {
                    ptype.append(rec.type[k]);
                }
                if (!ptype.isEmpty())
                {
                    if (ptype.findFirst("Apple_HFS") != String::InvalidIndex)
                    {
                        name += ".hfs";
                    }
                    else if (ptype.findFirst("Apple_APFS") != String::InvalidIndex)
                    {
                        name += ".apfs";
                    }
                }
                uint64 const byteLength = static_cast<uint64>(blocks) * 512ull;
                Data::ArchiveEntry ae{};
                ae.path = name;
                ae.isDirectory = false;
                ae.isSymlink = false;
                ae.size = byteLength;
                ae.compressedSize = byteLength;
                ae.mode = 0644u;
                result.appendMake(std::move(ae));
            }

            return result;
        }
    }

    ErrorResult<Data::DecoderError> PartitionArchiveDecoder::decode()
    {
        auto& source = getSource();
        sourceStream = source.stream;
        if (sourceStream == nullptr)
        {
            return Data::DecoderError::InvalidData;
        }
        archive.entries = getEntries();
        return makeSuccess<Data::DecoderError>();
    }

    void PartitionArchiveDecoder::close()
    {
        sourceStream.reset();
        archive.entries.removeAll();
    }

    Data::Archive const* PartitionArchiveDecoder::getArchive() const
    {
        return &archive;
    }

    Data::DataSource PartitionArchiveDecoder::getEntry(String const& entryPath) const
    {
        return createDataSource(entryPath);
    }

    Vector<Data::ArchiveEntry> PartitionArchiveDecoder::getEntries(String const& /*dirPath*/) const
    {
        Vector<Data::ArchiveEntry> result;
        if (sourceStream == nullptr)
        {
            return result;
        }

        Stream& s = *sourceStream;
        if (s.getLength() < 1024)
        {
            return result;
        }

        if (!s.seek(512, StreamSeekOrigin::Begin))
        {
            return result;
        }

        GptHeader hdr{};
        if (s.read(&hdr, sizeof(hdr)) != sizeof(hdr))
        {
            return result;
        }

        if (hdr.signature != 0x5452415020494645ull || hdr.sizeofPartitionEntry < sizeof(GptEntry))
        {
            // Try Apple Partition Map
            return readApm(s);
        }

        uint64 const tableOff = static_cast<uint64>(hdr.partitionEntryLba) * 512ull;
        uint64 const count = hdr.numPartitionEntries;
        uint32 const entrySize = hdr.sizeofPartitionEntry;

        if (!s.seek(static_cast<int64>(tableOff), StreamSeekOrigin::Begin))
        {
            return result;
        }

        for (uint64 i = 0; i < count; ++i)
        {
            Vector<uint8> entryBuf(entrySize);
            if (s.read(entryBuf.asMutablePointer(), entryBuf.getCount()) != entryBuf.getCount())
            {
                break;
            }

            GptEntry e{};
            std::memcpy(&e, entryBuf.asPointer(), std::min<usize>(sizeof(GptEntry), entryBuf.getCount()));

            if (isZeroGuid(e.typeGuid) || e.firstLba == 0 || e.lastLba == 0 || e.lastLba < e.firstLba)
            {
                continue;
            }

            String name = toUtf8(e.nameUtf16, 72);
            if (name.isEmpty())
            {
                name = "partition-" + StringUtilities::toString(i + 1);
            }

            uint64 const byteLength = (e.lastLba + 1ull - e.firstLba) * 512ull;

            Data::ArchiveEntry ae{};
            ae.path = name;
            ae.isDirectory = false;
            ae.isSymlink = false;
            ae.size = byteLength;
            ae.compressedSize = byteLength;
            ae.mode = 0644u;
            result.appendMake(std::move(ae));
        }

        return result;
    }

    bool PartitionArchiveDecoder::readEntryData(String const& entryPath, Vector<uint8>& out) const
    {
        out.removeAll();
        auto stream = createEntryStream(entryPath);
        if (stream == nullptr)
        {
            return false;
        }
        out.resize(static_cast<usize>(stream->getLength()));
        return stream->read(out.asMutablePointer(), out.getCount()) == out.getCount();
    }

    SharedPtr<Stream> PartitionArchiveDecoder::createEntryStream(String const& entryPath) const
    {
        if (sourceStream == nullptr)
        {
            return nullptr;
        }

        // Re-scan to locate the requested partition by name
        Stream& s = *sourceStream;
        if (!s.seek(512, StreamSeekOrigin::Begin))
        {
            return nullptr;
        }
        GptHeader hdr{};
        if (s.read(&hdr, sizeof(hdr)) != sizeof(hdr))
        {
            return nullptr;
        }

        if (hdr.signature != 0x5452415020494645ull || hdr.sizeofPartitionEntry < sizeof(GptEntry))
        {
            // APM lookup by name
            if (!s.seek(512, StreamSeekOrigin::Begin))
            {
                return nullptr;
            }
            ApmEntryRaw first{};
            if (s.read(&first, sizeof(first)) != sizeof(first) || be16(first.sig) != 0x504Du)
            {
                return nullptr;
            }
            uint32 total = be32(first.mapEntries);
            if (total == 0 || total > 4096)
            {
                total = 128;
            }

            if (!s.seek(512, StreamSeekOrigin::Begin))
            {
                return nullptr;
            }
            for (uint32 i = 0; i < total; ++i)
            {
                ApmEntryRaw rec{};
                if (s.read(&rec, sizeof(rec)) != sizeof(rec))
                {
                    break;
                }
                if (be16(rec.sig) != 0x504Du)
                {
                    continue;
                }
                String name;
                for (int k = 0; k < 32 && rec.name[k] != 0; ++k)
                {
                    name.append(rec.name[k]);
                }
                if (name.isEmpty())
                {
                    name = String("partition-") + StringUtilities::toString(i + 1);
                }
                String nameHfs = name + ".hfs";
                String nameApfs = name + ".apfs";
                if (name == entryPath || nameHfs == entryPath || nameApfs == entryPath)
                {
                    uint64 const byteOffset = static_cast<uint64>(be32(rec.startBlock)) * 512ull;
                    uint64 const byteLength = static_cast<uint64>(be32(rec.blockCount)) * 512ull;
                    return std::make_shared<SubStream>(sourceStream, static_cast<int64>(byteOffset), static_cast<int64>(byteLength));
                }
            }

            return nullptr;
        }

        uint64 const tableOff = static_cast<uint64>(hdr.partitionEntryLba) * 512ull;
        uint64 const count = hdr.numPartitionEntries;
        uint32 const entrySize = hdr.sizeofPartitionEntry;
        if (!s.seek(static_cast<int64>(tableOff), StreamSeekOrigin::Begin))
        {
            return nullptr;
        }
        for (uint64 i = 0; i < count; ++i)
        {
            Vector<uint8> entryBuf(entrySize);
            if (s.read(entryBuf.asMutablePointer(), entryBuf.getCount()) != entryBuf.getCount())
            {
                break;
            }
            GptEntry e{};
            std::memcpy(&e, entryBuf.asPointer(), std::min<usize>(sizeof(GptEntry), entryBuf.getCount()));
            if (isZeroGuid(e.typeGuid) || e.firstLba == 0 || e.lastLba < e.firstLba)
            {
                continue;
            }

            String name = toUtf8(e.nameUtf16, 72);
            if (name.isEmpty())
            {
                name = "partition-" + StringUtilities::toString(i + 1);
            }

            if (name == entryPath)
            {
                uint64 const byteOffset = e.firstLba * 512ull;
                uint64 const byteLength = (e.lastLba + 1ull - e.firstLba) * 512ull;
                return std::make_shared<SubStream>(sourceStream, static_cast<int64>(byteOffset), static_cast<int64>(byteLength));
            }
        }
        return nullptr;
    }

    Data::DataSource PartitionArchiveDecoder::createDataSource(String const& entryPath) const
    {
        auto stream = createEntryStream(entryPath);
        if (stream == nullptr)
        {
            return {};
        }

        Data::DataSource ds;
        ds.stream = std::move(stream);
        return ds;
    }
}
