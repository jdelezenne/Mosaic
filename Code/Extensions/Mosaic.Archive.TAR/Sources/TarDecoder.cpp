#include "TarDecoder.hpp"
#include "TarStructures.hpp"

#include "Mosaic/Builtins/Data/Archive.hpp"
#include "Ark/Compression/Gzip.hpp"
#include "Mosaic/Compression/Xz.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Core/TimeUtilities.hpp"
#include "Mosaic/Data/DataSource.hpp"
#include "Mosaic/Storage/MemoryStream.hpp"
#include "Mosaic/Storage/PathUtilities.hpp"
#include "Mosaic/Storage/StreamReader.hpp"

#include <chrono>
#include <cstring>

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(TarDecoder)

    namespace
    {
        using Mosaic::Archive::Tar::Header;
        using Mosaic::Archive::Tar::TarBlockSize;
        using Mosaic::Archive::Tar::TypeFlag;

        static bool isZeroBlock(uint8 const* block)
        {
            for (usize i = 0; i < TarBlockSize; ++i)
            {
                if (block[i] != 0)
                {
                    return false;
                }
            }

            return true;
        }

        static uint64 computeHeaderChecksum(uint8 const* block)
        {
            uint64 sum = 0;

            for (usize i = 0; i < TarBlockSize; ++i)
            {
                uint8 b = block[i];
                if (i >= 148 && i < 156)
                {
                    b = 0x20;
                }
                sum += b;
            }

            return sum;
        }

        struct PendingMeta
        {
            String paxPath;
            bool hasPaxPath = false;
            uint64 paxSize = 0;
            bool hasPaxSize = false;
            String gnuLongName;
            bool hasLongName = false;
            String linkPath;
            bool hasLinkPath = false;
            uint64 uid = 0;
            bool hasUid = false;
            uint64 gid = 0;
            bool hasGid = false;
            String uname;
            bool hasUname = false;
            String gname;
            bool hasGname = false;
            uint64 devMajor = 0;
            bool hasDevMajor = false;
            uint64 devMinor = 0;
            bool hasDevMinor = false;
            std::chrono::system_clock::time_point mtime{};
            bool hasMtime = false;
            std::chrono::system_clock::time_point atime{};
            bool hasAtime = false;
            std::chrono::system_clock::time_point ctime{};
            bool hasCtime = false;
            void removeAll()
            {
                hasPaxPath = false;
                hasPaxSize = false;
                hasLongName = false;
                hasLinkPath = false;
                hasUid = false;
                hasGid = false;
                hasUname = false;
                hasGname = false;
                hasDevMajor = false;
                hasDevMinor = false;
                hasMtime = false;
                hasAtime = false;
                hasCtime = false;
                paxPath.removeAll();
                gnuLongName.removeAll();
                linkPath.removeAll();
                uname.removeAll();
                gname.removeAll();
            }
        };

        static void parsePax(Vector<uint8> const& data, PendingMeta& out)
        {
            usize i = 0;
            while (i < data.getCount())
            {
                usize j = i;
                uint64 len = 0;
                while (j < data.getCount() && data[j] != ' ')
                {
                    char c = static_cast<char>(data[j]);

                    if (c < '0' || c > '9')
                    {
                        return;
                    }
                    len = len * 10u + static_cast<uint64>(c - '0');
                    ++j;
                }
                if (j >= data.getCount() || data[j] != ' ')
                {
                    return;
                }
                ++j;
                if (len == 0 || j + len - (j - i) > data.getCount())
                {
                    return;
                }

                usize recStart = j;
                usize recEnd = i + static_cast<usize>(len);
                if (recEnd > 0 && recEnd <= data.getCount() && data[recEnd - 1] == '\n')
                {
                    --recEnd;
                }

                usize eq = recStart;
                while (eq < recEnd && data[eq] != '=')
                {
                    ++eq;
                }
                if (eq < recEnd)
                {
                    String key(reinterpret_cast<char const*>(&data[recStart]), eq - recStart);
                    String value(reinterpret_cast<char const*>(&data[eq + 1]), recEnd - (eq + 1));

                    if (key == "path")
                    {
                        out.paxPath = value;
                        out.hasPaxPath = true;
                    }
                    else if (key == "linkpath")
                    {
                        out.linkPath = value;
                        out.hasLinkPath = true;
                    }
                    else if (key == "size")
                    {
                        out.paxSize = StringUtilities::parseDecimal(value.asPointer(), value.getCount());
                        out.hasPaxSize = true;
                    }
                    else if (key == "mtime")
                    {
                        out.mtime = TimeUtilities::epochStringToTimePoint(value);
                        out.hasMtime = true;
                    }
                    else if (key == "atime")
                    {
                        out.atime = TimeUtilities::epochStringToTimePoint(value);
                        out.hasAtime = true;
                    }
                    else if (key == "ctime")
                    {
                        out.ctime = TimeUtilities::epochStringToTimePoint(value);
                        out.hasCtime = true;
                    }
                    else if (key == "uid")
                    {
                        out.uid = StringUtilities::parseDecimal(value.asPointer(), value.getCount());
                        out.hasUid = true;
                    }
                    else if (key == "gid")
                    {
                        out.gid = StringUtilities::parseDecimal(value.asPointer(), value.getCount());
                        out.hasGid = true;
                    }
                    else if (key == "uname")
                    {
                        out.uname = value;
                        out.hasUname = true;
                    }
                    else if (key == "gname")
                    {
                        out.gname = value;
                        out.hasGname = true;
                    }
                    else if (key == "devmajor")
                    {
                        out.devMajor = StringUtilities::parseDecimal(value.asPointer(), value.getCount());
                        out.hasDevMajor = true;
                    }
                    else if (key == "devminor")
                    {
                        out.devMinor = StringUtilities::parseDecimal(value.asPointer(), value.getCount());
                        out.hasDevMinor = true;
                    }
                }
                i = i + static_cast<usize>(len);
            }
        }
    }

    ErrorResult<Data::DecoderError> TarDecoder::decode()
    {
        if (archive.entries.getCount() > 0)
        {
            return makeSuccess<Data::DecoderError>();
        }

        auto& sourceStream = getSource().stream;

        archive.entries.removeAll();

        // For listing, build workingStream possibly decompressed
        workingStream = sourceStream;
        uint8 magic[6]{};
        int64 pos0 = sourceStream->getPosition();
        sourceStream->read(magic, 6);
        sourceStream->seek(pos0, StreamSeekOrigin::Begin);
        bool const isGzip = (magic[0] == 0x1F && magic[1] == 0x8B);
        bool const isXz = (magic[0] == 0xFD && magic[1] == '7' && magic[2] == 'z' && magic[3] == 'X' && magic[4] == 'Z' && magic[5] == 0x00);
        if (isGzip || isXz)
        {
            Vector<uint8> input;
            input.resize(static_cast<usize>(sourceStream->getLength()));
            if (sourceStream->read(input.asMutablePointer(), input.getCount()) != input.getCount())
            {
                return Data::DecoderError::IoError;
            }

            if (isGzip)
            {
                uint32 expected = 0;
                if (input.getCount() >= 4)
                {
                    std::memcpy(&expected, input.asPointer() + (input.getCount() - 4), 4);
                }

                usize candidates[3] = {
                    expected != 0 ? static_cast<usize>(expected) : static_cast<usize>(input.getCount() * 6ull),
                    static_cast<usize>(input.getCount() * 12ull),
                    static_cast<usize>(input.getCount() * 24ull),
                };

                for (usize cap : candidates)
                {
                    Vector<uint8> outBuf;
                    outBuf.resize(cap);
                    usize outSize = 0;

                    if (Ark::Compression::gzipDecompress(Ark::Compression::GzipParams{input.asMutablePointer(), input.getCount(), outBuf.asMutablePointer(), outBuf.getCount(), &outSize}))
                    {
                        outBuf.resize(outSize);
                        workingStream = Mosaic::makeShared<MemoryStream>(std::move(outBuf));
                        break;
                    }
                }
            }
            else if (isXz)
            {
                Vector<uint8> outBuf;
                outBuf.resize(static_cast<usize>(input.getCount() * 6ull));
                usize outSize = 0;
                if (Compression::xzDecompress(Compression::XzParams{input.asMutablePointer(), input.getCount(), outBuf.asMutablePointer(), outBuf.getCount(), &outSize}))
                {
                    outBuf.resize(outSize);
                    workingStream = Mosaic::makeShared<MemoryStream>(std::move(outBuf));
                }
            }
        }

        // Build entries index
        if (!workingStream)
        {
            return Data::DecoderError::InvalidData;
        }

        Stream& stream = *workingStream;
        stream.seek(0, StreamSeekOrigin::Begin);
        StreamReader reader(stream);
        Vector<uint8> block(Mosaic::Archive::Tar::TarBlockSize);
        PendingMeta pending;
        while (true)
        {
            if (reader.readBytes(block.asMutablePointer(), block.getCount()) == false)
            {
                break;
            }

            if (isZeroBlock(block.asPointer()))
            {
                break;
            }

            Header hdr{};
            std::memcpy(&hdr, block.asPointer(), sizeof(Header));
            uint64 const storedCks = StringUtilities::parseOctal(hdr.chksum, sizeof(hdr.chksum));
            uint64 const calcCks = computeHeaderChecksum(block.asPointer());
            if (storedCks != calcCks)
            {
                break;
            }

            uint64 const rawSize = StringUtilities::parseOctal(hdr.size, sizeof(hdr.size));
            uint64 const dataBlocks = (rawSize + Mosaic::Archive::Tar::TarBlockSize - 1) / Mosaic::Archive::Tar::TarBlockSize;
            char type = hdr.typeflag;

            if (type == static_cast<char>(TypeFlag::ExtendedHeader) || type == static_cast<char>(TypeFlag::GlobalExtendedHeader))
            {
                Vector<uint8> pax;
                pax.resize(static_cast<usize>(rawSize));
                if (rawSize > 0)
                {
                    if (stream.read(pax.asMutablePointer(), pax.getCount()) != pax.getCount())
                    {
                        break;
                    }
                }
                parsePax(pax, pending);
                if (dataBlocks > 0)
                {
                    int64 const skipBytes = static_cast<int64>(dataBlocks * Mosaic::Archive::Tar::TarBlockSize - pax.getCount());

                    if (skipBytes > 0)
                    {
                        int64 const pos = stream.getPosition();
                        if (!stream.seek(pos + skipBytes, StreamSeekOrigin::Begin))
                        {
                            break;
                        }
                    }
                }
                continue;
            }

            if (type == static_cast<char>(TypeFlag::LongName))
            {
                Vector<uint8> nameData;
                nameData.resize(static_cast<usize>(rawSize));
                if (rawSize > 0)
                {
                    if (stream.read(nameData.asMutablePointer(), nameData.getCount()) != nameData.getCount())
                    {
                        break;
                    }
                }
                pending.gnuLongName.replaceAll(reinterpret_cast<char const*>(nameData.asPointer()), nameData.getCount());
                if (!pending.gnuLongName.isEmpty() && pending.gnuLongName.back() == '\0')
                {
                    pending.gnuLongName.removeLast();
                }
                pending.hasLongName = true;
                if (dataBlocks > 0)
                {
                    int64 const skipBytes = static_cast<int64>(dataBlocks * Mosaic::Archive::Tar::TarBlockSize - nameData.getCount());

                    if (skipBytes > 0)
                    {
                        int64 const pos = stream.getPosition();
                        if (!stream.seek(pos + skipBytes, StreamSeekOrigin::Begin))
                        {
                            break;
                        }
                    }
                }
                continue;
            }
            String name;
            if (pending.hasLongName)
            {
                name = pending.gnuLongName;
            }
            else if (pending.hasPaxPath)
            {
                name = pending.paxPath;
            }
            else if (hdr.prefix[0] != '\0')
            {
                name = String(hdr.prefix, strnlen(hdr.prefix, sizeof(hdr.prefix)));
                name += "/";
                name += String(hdr.name, strnlen(hdr.name, sizeof(hdr.name)));
            }
            else
            {
                name = String(hdr.name, strnlen(hdr.name, sizeof(hdr.name)));
            }
            name = PathUtilities::normalizePosix(name);
            uint64 const fileSize = pending.hasPaxSize ? pending.paxSize : rawSize;
            bool const isDir = type == static_cast<char>(TypeFlag::Directory) || (!name.isEmpty() && name.back() == '/');
            auto modified = std::chrono::system_clock::time_point{};
            if (pending.hasMtime)
            {
                modified = pending.mtime;
            }
            else
            {
                auto s = std::chrono::seconds(StringUtilities::parseOctal(hdr.mtime, sizeof(hdr.mtime)));
                modified = std::chrono::system_clock::time_point(std::chrono::duration_cast<std::chrono::system_clock::duration>(s));
            }
            auto accessed = pending.hasAtime ? pending.atime : std::chrono::system_clock::time_point{};
            auto created = pending.hasCtime ? pending.ctime : std::chrono::system_clock::time_point{};
            archive.entries.append(Data::ArchiveEntry{
                .path = name,
                .isDirectory = isDir,
                .isSymlink = false,
                .size = fileSize,
                .compressedSize = fileSize,
                .crc32 = 0,
                .compressionMethod = 0,
                .mode = static_cast<uint32>(StringUtilities::parseOctal(hdr.mode, sizeof(hdr.mode)) & 07777u),
                .modifiedTime = modified,
                .accessedTime = accessed,
                .createdTime = created,
            });
            pending.removeAll();
            uint64 const skipBlocks = (fileSize + Mosaic::Archive::Tar::TarBlockSize - 1) / Mosaic::Archive::Tar::TarBlockSize;
            if (skipBlocks > 0)
            {
                int64 const skipBytes = static_cast<int64>(skipBlocks * Mosaic::Archive::Tar::TarBlockSize);
                int64 const pos = stream.getPosition();
                if (!stream.seek(pos + skipBytes, StreamSeekOrigin::Begin))
                {
                    break;
                }
            }
        }
        return makeSuccess<Data::DecoderError>();
    }

    Vector<Data::ArchiveEntry> TarDecoder::getEntries(String const& /*dirPath*/) const
    {
        return archive.entries;
    }

    bool TarDecoder::readEntryData(String const& entryPath, Vector<uint8>& out) const
    {
        if (!workingStream)
        {
            return false;
        }
        Stream& stream = *workingStream;
        StreamReader reader(stream);
        Vector<uint8> block(TarBlockSize);
        PendingMeta pending;

        while (true)
        {
            if (reader.readBytes(block.asMutablePointer(), block.getCount()) == false)
            {
                return false;
            }

            if (isZeroBlock(block.asPointer()))
            {
                return false;
            }

            Header hdr{};
            std::memcpy(&hdr, block.asPointer(), sizeof(Header));

            uint64 const storedCks = StringUtilities::parseOctal(hdr.chksum, sizeof(hdr.chksum));
            uint64 const calcCks = computeHeaderChecksum(block.asPointer());
            if (storedCks != calcCks)
            {
                MOSAIC_LOG_ERROR("TAR", "Header checksum mismatch (computed {}, stored {})", calcCks, storedCks);
                return false;
            }

            uint64 const rawSize = StringUtilities::parseOctal(hdr.size, sizeof(hdr.size));
            uint64 const dataBlocks = (rawSize + TarBlockSize - 1) / TarBlockSize;

            char type = hdr.typeflag;
            if (type == static_cast<char>(TypeFlag::ExtendedHeader) || type == static_cast<char>(TypeFlag::GlobalExtendedHeader))
            {
                Vector<uint8> pax;
                pax.resize(static_cast<usize>(rawSize));
                if (rawSize > 0)
                {
                    if (stream.read(pax.asMutablePointer(), pax.getCount()) != pax.getCount())
                    {
                        return false;
                    }
                }
                parsePax(pax, pending);
                if (dataBlocks > 0)
                {
                    int64 const skipBytes = static_cast<int64>(dataBlocks * TarBlockSize - pax.getCount());

                    if (skipBytes > 0)
                    {
                        int64 const pos = stream.getPosition();
                        if (!stream.seek(pos + skipBytes, StreamSeekOrigin::Begin))
                        {
                            return false;
                        }
                    }
                }
                continue;
            }

            if (type == static_cast<char>(TypeFlag::LongName))
            {
                Vector<uint8> nameData;
                nameData.resize(static_cast<usize>(rawSize));
                if (rawSize > 0)
                {
                    if (stream.read(nameData.asMutablePointer(), nameData.getCount()) != nameData.getCount())
                    {
                        return false;
                    }
                }
                pending.gnuLongName.replaceAll(reinterpret_cast<char const*>(nameData.asPointer()), nameData.getCount());
                if (!pending.gnuLongName.isEmpty() && pending.gnuLongName.back() == '\0')
                {
                    pending.gnuLongName.removeLast();
                }
                pending.hasLongName = true;
                if (dataBlocks > 0)
                {
                    int64 const skipBytes = static_cast<int64>(dataBlocks * TarBlockSize - nameData.getCount());

                    if (skipBytes > 0)
                    {
                        int64 const pos = stream.getPosition();
                        if (!stream.seek(pos + skipBytes, StreamSeekOrigin::Begin))
                        {
                            return false;
                        }
                    }
                }
                continue;
            }

            String name;
            if (pending.hasLongName)
            {
                name = pending.gnuLongName;
            }
            else if (pending.hasPaxPath)
            {
                name = pending.paxPath;
            }
            else if (hdr.prefix[0] != '\0')
            {
                name = String(hdr.prefix, strnlen(hdr.prefix, sizeof(hdr.prefix)));
                name += "/";
                name += String(hdr.name, strnlen(hdr.name, sizeof(hdr.name)));
            }
            else
            {
                name = String(hdr.name, strnlen(hdr.name, sizeof(hdr.name)));
            }
            name = PathUtilities::normalizePosix(name);

            uint64 const fileSize = pending.hasPaxSize ? pending.paxSize : rawSize;
            bool const isDir = type == static_cast<char>(TypeFlag::Directory) || (!name.isEmpty() && name.back() == '/');

            if (name == entryPath)
            {
                if (isDir)
                {
                    out.removeAll();
                    return true;
                }
                out.resize(static_cast<usize>(fileSize));
                if (fileSize > 0)
                {
                    if (stream.read(out.asMutablePointer(), out.getCount()) != out.getCount())
                    {
                        return false;
                    }
                }
                return true;
            }

            pending.removeAll();

            uint64 const skipBlocks = (fileSize + TarBlockSize - 1) / TarBlockSize;
            if (skipBlocks > 0)
            {
                int64 const skipBytes = static_cast<int64>(skipBlocks * TarBlockSize);
                int64 const pos = stream.getPosition();
                if (!stream.seek(pos + skipBytes, StreamSeekOrigin::Begin))
                {
                    return false;
                }
            }
        }
    }

    std::shared_ptr<Stream> TarDecoder::createEntryStream(String const& path) const
    {
        Vector<uint8> data;
        if (!readEntryData(path, data))
        {
            return nullptr;
        }
        return std::make_shared<MemoryStream>(std::move(data));
    }

    Data::DataSource TarDecoder::getEntry(String const& entryPath) const
    {
        return createDataSource(entryPath);
    }

    Data::DataSource TarDecoder::createDataSource(String const& path) const
    {
        auto stream = createEntryStream(path);
        if (stream == nullptr)
        {
            return {};
        }
        Data::DataSource ds;
        ds.stream = std::move(stream);
        return ds;
    }
}
