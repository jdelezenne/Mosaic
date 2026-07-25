#include "IsoArchiveDecoder.hpp"
#include "IsoStructures.hpp"

#include "Mosaic/Builtins/Data/Archive.hpp"
#include "Mosaic/Storage/FileStream.hpp"
#include "Mosaic/Storage/MemoryStream.hpp"
#include "Mosaic/Storage/SubStream.hpp"

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(IsoArchiveDecoder)

    namespace
    {
        using DiskImage::Iso9660::DirectoryRecord;
        using DiskImage::Iso9660::FileFlagDirectory;
        using DiskImage::Iso9660::IsoSectorSize;
        using DiskImage::Iso9660::PrimaryVolumeDescriptor;
        using DiskImage::Iso9660::PrimaryVolumeDescriptorSector;
        using DiskImage::Iso9660::VolumeDescriptor;
        using DiskImage::Iso9660::VolumeDescriptorTypePrimary;
        using DiskImage::Iso9660::VolumeDescriptorTypeSupplementary;
        using DiskImage::Iso9660::VolumeDescriptorTypeTerminator;

        static uint32 le32(uint32 v)
        {
            return v;
        }

        static uint32 dirExtentLe(DirectoryRecord const& r)
        {
            return le32(r.extentLocationLe);
        }

        static uint32 dirSizeLe(DirectoryRecord const& r)
        {
            return le32(r.dataLengthLe);
        }

        static String decodeUcs2beToUtf8(uint8 const* data, size_t len)
        {
            String out;

            for (size_t i = 0; i + 1 < len; i += 2)
            {
                uint16 code = static_cast<uint16>((data[i] << 8) | data[i + 1]);

                if (code == 0)
                {
                    break;
                }

                if (code < 0x80)
                {
                    out.append(static_cast<char>(code));
                }
                else if (code < 0x800)
                {
                    out.append(static_cast<char>(0xC0 | ((code >> 6) & 0x1F)));
                    out.append(static_cast<char>(0x80 | (code & 0x3F)));
                }
                else
                {
                    out.append(static_cast<char>(0xE0 | ((code >> 12) & 0x0F)));
                    out.append(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
                    out.append(static_cast<char>(0x80 | (code & 0x3F)));
                }
            }

            return out;
        }

        struct VolumeInfo
        {
            PrimaryVolumeDescriptor pvd{};
            bool hasPvd = false;
            PrimaryVolumeDescriptor svd{};
            bool hasSvd = false;
        };

        static VolumeInfo readVolumeInfo(Stream& stream)
        {
            VolumeInfo volumeInfo;

            if (!stream.seek(static_cast<int64>(PrimaryVolumeDescriptorSector) * IsoSectorSize, StreamSeekOrigin::Begin))
            {
                return volumeInfo;
            }

            while (true)
            {
                VolumeDescriptor volumeDescriptor{};

                if (stream.read(&volumeDescriptor, sizeof(volumeDescriptor)) != sizeof(volumeDescriptor))
                {
                    break;
                }

                if (volumeDescriptor.type == VolumeDescriptorTypeTerminator)
                {
                    break;
                }

                if (std::memcmp(volumeDescriptor.id, "CD001", 5) != 0 || volumeDescriptor.version != 1)
                {
                    continue;
                }

                if (volumeDescriptor.type == VolumeDescriptorTypePrimary)
                {
                    std::memcpy(&volumeInfo.pvd, &volumeDescriptor, sizeof(volumeInfo.pvd));
                    volumeInfo.hasPvd = true;
                }
                else if (volumeDescriptor.type == VolumeDescriptorTypeSupplementary)
                {
                    std::memcpy(&volumeInfo.svd, &volumeDescriptor, sizeof(volumeInfo.svd));
                    volumeInfo.hasSvd = true;
                }
            }

            return volumeInfo;
        }

        static bool parseIsoDate(uint8 const* d, std::chrono::system_clock::time_point& result)
        {
            int year = d[0];
            int month = d[1];
            int day = d[2];
            int hour = d[3];
            int minute = d[4];
            int second = d[5];
            // d[6] is GMT offset in 15-minute intervals; ignored for now

            std::tm t{};
            t.tm_year = (year >= 70 ? 1900 + year : 2000 + year) - 1900;
            t.tm_mon = month > 0 ? month - 1 : 0;
            t.tm_mday = day;
            t.tm_hour = hour;
            t.tm_min = minute;
            t.tm_sec = second;

#if defined(_WIN32)
            time_t tt = _mkgmtime(&t);
#else
            time_t tt = timegm(&t);
#endif

            if (tt <= 0)
            {
                return false;
            }

            result = std::chrono::system_clock::from_time_t(tt);
            return true;
        }

        static void parseSystemUse(
            DirectoryRecord const& record,
            uint8 const* base,
            size_t recordOffset,
            String& rrName,
            bool& isSymlink,
            uint32& mode,
            bool& hasMtime,
            std::chrono::system_clock::time_point& mtime)
        {
            size_t header = recordOffset + sizeof(DirectoryRecord);
            size_t nameLen = record.fileIdentifierLength;
            size_t padded = (nameLen & 1) == 0 ? 0 : 1;
            size_t sysUse = header + nameLen + padded;
            size_t end = recordOffset + record.length;

            isSymlink = false;
            rrName.removeAll();
            mode = 0;
            hasMtime = false;
            size_t p = sysUse;

            while (p + 4 <= end)
            {
                char sig1 = static_cast<char>(base[p + 0]);
                char sig2 = static_cast<char>(base[p + 1]);
                uint8 len = base[p + 2];
                uint8 ver = base[p + 3];

                if (len < 4 || p + len > end)
                {
                    break;
                }

                if (sig1 == 'N' && sig2 == 'M')
                {
                    rrName.replaceAll(reinterpret_cast<char const*>(base + p + 4), len - 4);
                }
                else if (sig1 == 'P' && sig2 == 'X')
                {
                    if (len >= 12)
                    {
                        uint32 m = 0;
                        std::memcpy(&m, base + p + 4, 4);
                        mode = m;
                    }
                }
                else if (sig1 == 'S' && sig2 == 'L')
                {
                    isSymlink = true;
                }
                else if (sig1 == 'T' && sig2 == 'F')
                {
                    if (len >= 5)
                    {
                        uint8 flags = base[p + 4];
                        size_t q = p + 5;

                        if ((flags & 0x02) != 0 && q + 7 <= p + len)
                        {
                            // mtime present in 7-byte format
                            hasMtime = parseIsoDate(base + q, mtime);
                        }
                    }
                }

                p += len;
            }
        }

        static void traverse(
            Stream& stream,
            uint32 extent,
            uint32 size,
            bool joliet,
            String const& parent,
            Vector<Data::ArchiveEntry>& out)
        {
            int64 const offset = static_cast<int64>(extent) * IsoSectorSize;

            if (!stream.seek(offset, StreamSeekOrigin::Begin))
            {
                return;
            }

            Vector<uint8> buffer(size);
            if (stream.read(buffer.asMutablePointer(), buffer.getCount()) != buffer.getCount())
            {
                return;
            }

            size_t pos = 0;
            while (pos + sizeof(DirectoryRecord) <= buffer.getCount())
            {
                DirectoryRecord const* record = reinterpret_cast<DirectoryRecord const*>(&buffer[pos]);

                if (record->length == 0)
                {
                    size_t const next = ((pos / IsoSectorSize) + 1) * IsoSectorSize;
                    pos = next;
                    continue;
                }

                if (pos + record->length > buffer.getCount())
                {
                    break;
                }

                size_t nameStart = pos + sizeof(DirectoryRecord);
                size_t nameLen = record->fileIdentifierLength;

                if (nameLen == 1 && (buffer[nameStart] == 0 || buffer[nameStart] == 1))
                {
                    pos += record->length;
                    continue;
                }

                String name;
                if (joliet)
                {
                    name = decodeUcs2beToUtf8(&buffer[nameStart], nameLen);
                }
                else
                {
                    name.replaceAll(reinterpret_cast<char const*>(&buffer[nameStart]), nameLen);
                    size_t semi = name.findFirstOf(';');

                    if (semi != String::InvalidIndex)
                    {
                        name.resize(semi);
                    }
                }

                String rrName;
                bool isSymlink = false;
                uint32 mode = 0;
                bool hasMtime = false;
                std::chrono::system_clock::time_point mtimeRec{};
                parseSystemUse(*record, buffer.asPointer(), pos, rrName, isSymlink, mode, hasMtime, mtimeRec);

                if (!rrName.isEmpty())
                {
                    name = rrName;
                }

                bool const isDir = (record->fileFlags & FileFlagDirectory) != 0;
                String fullPath = parent.isEmpty() ? name : parent + "/" + name;

                Data::ArchiveEntry entry{
                    .path = fullPath,
                    .isDirectory = isDir,
                    .isSymlink = isSymlink,
                    .size = dirSizeLe(*record),
                    .compressedSize = dirSizeLe(*record),
                    .mode = mode,
                };

                if (!hasMtime)
                {
                    parseIsoDate(record->recordingDate, entry.modifiedTime);
                }
                else
                {
                    entry.modifiedTime = mtimeRec;
                }

                out.append(std::move(entry));

                if (isDir)
                {
                    traverse(stream, dirExtentLe(*record), dirSizeLe(*record), joliet, fullPath, out);
                }

                pos += record->length;
            }
        }

        static bool findPath(
            Stream& stream,
            PrimaryVolumeDescriptor const& volumeDescriptor,
            bool joliet,
            String const& path,
            DirectoryRecord& outRec)
        {
            auto split = [](String const& s)
            {
                Vector<String> parts;
                size_t i = 0;

                while (i < s.getCount())
                {
                    size_t j = s.findFirstOf('/', i);

                    if (j == String::InvalidIndex)
                    {
                        j = s.getCount();
                    }

                    if (j > i)
                    {
                        parts.appendMake(s.substring(i, j - i));
                    }

                    i = j + 1;
                }

                return parts;
            };

            DirectoryRecord const& root = *reinterpret_cast<DirectoryRecord const*>(volumeDescriptor.rootDirectoryRecord);
            uint32 curExtent = dirExtentLe(root);
            uint32 curSize = dirSizeLe(root);
            Vector<String> components = split(path);

            if (components.isEmpty())
            {
                outRec = root;
                return true;
            }

            for (size_t idx = 0; idx < components.getCount(); ++idx)
            {
                int64 const off = static_cast<int64>(curExtent) * IsoSectorSize;
                if (!stream.seek(off, StreamSeekOrigin::Begin))
                {
                    return false;
                }

                Vector<uint8> buf(curSize);
                if (stream.read(buf.asMutablePointer(), buf.getCount()) != buf.getCount())
                {
                    return false;
                }

                bool found = false;
                size_t pos = 0;
                while (pos + sizeof(DirectoryRecord) <= buf.getCount())
                {
                    DirectoryRecord const* record = reinterpret_cast<DirectoryRecord const*>(&buf[pos]);

                    if (record->length == 0)
                    {
                        size_t const next = ((pos / IsoSectorSize) + 1) * IsoSectorSize;
                        pos = next;
                        continue;
                    }

                    if (pos + record->length > buf.getCount())
                    {
                        break;
                    }

                    size_t nameStart = pos + sizeof(DirectoryRecord);
                    size_t nameLen = record->fileIdentifierLength;

                    if (nameLen == 1 && (buf[nameStart] == 0 || buf[nameStart] == 1))
                    {
                        pos += record->length;
                        continue;
                    }

                    String name;

                    if (joliet)
                    {
                        name = decodeUcs2beToUtf8(&buf[nameStart], nameLen);
                    }
                    else
                    {
                        name.replaceAll(reinterpret_cast<char const*>(&buf[nameStart]), nameLen);
                        size_t semi = name.findFirstOf(';');

                        if (semi != String::InvalidIndex)
                        {
                            name.resize(semi);
                        }
                    }

                    String rrName;
                    bool isSymlink = false;
                    uint32 mode = 0;
                    bool hasMtime = false;
                    std::chrono::system_clock::time_point mtimeRec{};
                    parseSystemUse(*record, buf.asPointer(), pos, rrName, isSymlink, mode, hasMtime, mtimeRec);

                    if (!rrName.isEmpty())
                    {
                        name = rrName;
                    }

                    if (name == components[idx])
                    {
                        if (idx + 1 == components.getCount())
                        {
                            outRec = *record;
                            return true;
                        }

                        // descend
                        curExtent = dirExtentLe(*record);
                        curSize = dirSizeLe(*record);
                        found = true;
                        break;
                    }

                    pos += record->length;
                }

                if (!found)
                {
                    return false;
                }
            }

            return false;
        }
    }

    ErrorResult<Data::DecoderError> IsoArchiveDecoder::decode()
    {
        auto& source = getSource();
        sourceStream = source.stream;
        if (sourceStream == nullptr)
        {
            return Data::DecoderError::InvalidData;
        }
        return makeSuccess<Data::DecoderError>();
    }

    void IsoArchiveDecoder::close()
    {
        sourceStream.reset();
    }

    Vector<Data::ArchiveEntry> IsoArchiveDecoder::getEntries(String const& /*dirPath*/) const
    {
        Vector<Data::ArchiveEntry> result;

        if (sourceStream == nullptr)
        {
            return result;
        }

        Stream& s = *sourceStream;
        VolumeInfo volumeInfo = readVolumeInfo(s);
        PrimaryVolumeDescriptor const* vdesc = volumeInfo.hasSvd ? &volumeInfo.svd : (volumeInfo.hasPvd ? &volumeInfo.pvd : nullptr);

        if (vdesc == nullptr)
        {
            return result;
        }

        DirectoryRecord const& root = *reinterpret_cast<DirectoryRecord const*>(vdesc->rootDirectoryRecord);
        traverse(s, dirExtentLe(root), dirSizeLe(root), volumeInfo.hasSvd, String(), result);
        return result;
    }

    Data::Archive const* IsoArchiveDecoder::getArchive() const
    {
        return nullptr;
    }

    Data::DataSource IsoArchiveDecoder::getEntry(String const& entryPath) const
    {
        return createDataSource(entryPath);
    }

    bool IsoArchiveDecoder::readEntryData(String const& entryPath, Vector<uint8>& out) const
    {
        out.removeAll();

        if (sourceStream == nullptr)
        {
            return false;
        }

        Stream& s = *sourceStream;
        VolumeInfo volumeInfo = readVolumeInfo(s);
        PrimaryVolumeDescriptor const* vdesc = volumeInfo.hasSvd ? &volumeInfo.svd : (volumeInfo.hasPvd ? &volumeInfo.pvd : nullptr);

        if (vdesc == nullptr)
        {
            return false;
        }

        DirectoryRecord record{};
        if (!findPath(s, *vdesc, volumeInfo.hasSvd, entryPath, record))
        {
            return false;
        }

        if ((record.fileFlags & FileFlagDirectory) != 0)
        {
            out.removeAll();
            return true;
        }

        uint32 const extent = dirExtentLe(record);
        uint32 const size = dirSizeLe(record);
        int64 const off = static_cast<int64>(extent) * IsoSectorSize;

        if (!s.seek(off, StreamSeekOrigin::Begin))
        {
            return false;
        }

        out.resize(size);
        return s.read(out.asMutablePointer(), out.getCount()) == out.getCount();
    }

    std::shared_ptr<Stream> IsoArchiveDecoder::createEntryStream(String const& entryPath) const
    {
        Vector<uint8> data;
        if (!readEntryData(entryPath, data))
        {
            return nullptr;
        }

        return std::make_shared<MemoryStream>(std::move(data));
    }

    Data::DataSource IsoArchiveDecoder::createDataSource(String const& entryPath) const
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
