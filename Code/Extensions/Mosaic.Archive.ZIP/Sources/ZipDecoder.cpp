#include "ZipDecoder.hpp"
#include "ZipStructures.hpp"

#include "Mosaic/Builtins/Data/Archive.hpp"
#include "Mosaic/Core/TimeUtilities.hpp"
#include "Mosaic/Data/DataSource.hpp"
#include "Mosaic/Storage/DeflateDecompressStream.hpp"
#include "Mosaic/Storage/MemoryStream.hpp"
#include "Mosaic/Storage/SubStream.hpp"

namespace Mosaic::Archive::Zip
{
    ErrorResult<Data::DecoderError> ZipDecoder::decode()
    {
        Stream& sourceStream = *this->source.stream;

        int64 const fileLen = sourceStream.getLength();
        if (fileLen <= 0)
        {
            return Data::DecoderError::InvalidData;
        }

        int64 const maxEocdSearch = std::min<int64>(fileLen, 0xFFFF + 22 + 1024);
        int64 const searchStart = fileLen - maxEocdSearch;
        sourceStream.seek(searchStart, StreamSeekOrigin::Begin);

        Vector<uint8> tail;
        tail.resize(static_cast<usize>(maxEocdSearch));
        if (sourceStream.read(tail.asMutablePointer(), tail.getCount()) != tail.getCount())
        {
            return Data::DecoderError::IoError;
        }

        ssize_t eocdPos = -1;
        for (ssize_t i = static_cast<ssize_t>(tail.getCount()) - 22; i >= 0; --i)
        {
            uint32 sig = 0;
            std::memcpy(&sig, tail.asPointer() + i, 4);
            if (sig == EndOfCentralDirectorySignature)
            {
                eocdPos = i;
                break;
            }
        }
        if (eocdPos < 0)
        {
            return Data::DecoderError::UnsupportedFormat;
        }

        EndOfCentralDirectory eocd{};
        std::memcpy(&eocd, tail.asPointer() + eocdPos, sizeof(EndOfCentralDirectory));

        uint64 totalEntries = eocd.totalEntries;
        uint64 centralDirSize = eocd.centralDirSize;
        uint64 centralDirOffset = eocd.centralDirOffset;

        bool useZip64 = (eocd.totalEntries == 0xFFFFu || eocd.centralDirOffset == 0xFFFFFFFFu || eocd.centralDirSize == 0xFFFFFFFFu);

        if (eocd.diskNumber != 0 || eocd.centralDirStartDisk != 0 || eocd.numEntriesOnDisk != eocd.totalEntries)
        {
            return Data::DecoderError::UnsupportedFormat;
        }
        if (useZip64)
        {
            ssize_t locatorPos = -1;
            for (ssize_t i = eocdPos - 20; i >= 0; --i)
            {
                uint32 sig = 0;
                std::memcpy(&sig, tail.asPointer() + i, 4);
                if (sig == Zip64EndOfCentralDirectoryLocatorSignature)
                {
                    locatorPos = i;
                    break;
                }
            }

            if (locatorPos >= 0)
            {
                Zip64EndOfCentralDirectoryLocator loc{};
                std::memcpy(&loc, tail.asPointer() + locatorPos, sizeof(loc));

                uint64 const zip64Offset = loc.zip64EocdOffset;
                sourceStream.seek(static_cast<int64>(zip64Offset), StreamSeekOrigin::Begin);

                Zip64EndOfCentralDirectory zip64{};
                if (sourceStream.read(&zip64, sizeof(zip64)) != sizeof(zip64))
                {
                    return Data::DecoderError::IoError;
                }

                totalEntries = zip64.totalEntries;
                centralDirSize = zip64.centralDirSize;
                centralDirOffset = zip64.centralDirOffset;
            }
        }

        if (centralDirOffset + centralDirSize > static_cast<uint64>(fileLen))
        {
            return Data::DecoderError::InvalidData;
        }

        sourceStream.seek(static_cast<int64>(centralDirOffset), StreamSeekOrigin::Begin);
        int64 const centralDirEnd = static_cast<int64>(centralDirOffset + centralDirSize);

        archive.entries.reserve(static_cast<usize>(totalEntries));
        while (sourceStream.getPosition() < centralDirEnd)
        {
            CentralDirectoryFileHeader hdr{};
            if (sourceStream.read(&hdr, sizeof(hdr)) != sizeof(hdr))
            {
                break;
            }

            if (hdr.signature != CentralDirectoryFileHeaderSignature)
            {
                break;
            }

            Vector<uint8> nameBuf;
            nameBuf.resize(hdr.fileNameLength);

            if (!nameBuf.isEmpty())
            {
                if (sourceStream.read(nameBuf.asMutablePointer(), nameBuf.getCount()) != nameBuf.getCount())
                {
                    break;
                }
            }

            Vector<uint8> extraBuf;
            extraBuf.resize(hdr.extraFieldLength);

            if (!extraBuf.isEmpty())
            {
                if (sourceStream.read(extraBuf.asMutablePointer(), extraBuf.getCount()) != extraBuf.getCount())
                {
                    break;
                }
            }

            if (hdr.fileCommentLength > 0)
            {
                if (!sourceStream.seek(hdr.fileCommentLength, StreamSeekOrigin::Current))
                {
                    break;
                }
            }

            String path(reinterpret_cast<char const*>(nameBuf.asPointer()), nameBuf.getCount());
            if (path.contains("\r") || path.contains("\n"))
            {
                continue;
            }

            uint64 compSize = hdr.compressedSize;
            uint64 uncompSize = hdr.uncompressedSize;
            uint64 localOffset = hdr.localHeaderOffset;

            usize extraPos = 0;
            while (extraPos + sizeof(ExtraFieldHeader) <= extraBuf.getCount())
            {
                ExtraFieldHeader ef{};
                std::memcpy(&ef, extraBuf.asPointer() + extraPos, sizeof(ef));

                extraPos += sizeof(ef);
                if (extraPos + ef.dataSize > extraBuf.getCount())
                {
                    break;
                }

                if (ef.headerId == Zip64ExtraFieldId)
                {
                    usize zpos = extraPos;

                    if (uncompSize == 0xFFFFFFFFu && zpos + sizeof(uint64) <= extraBuf.getCount())
                    {
                        std::memcpy(&uncompSize, extraBuf.asPointer() + zpos, sizeof(uint64));
                        zpos += sizeof(uint64);
                    }

                    if (compSize == 0xFFFFFFFFu && zpos + sizeof(uint64) <= extraBuf.getCount())
                    {
                        std::memcpy(&compSize, extraBuf.asPointer() + zpos, sizeof(uint64));
                        zpos += sizeof(uint64);
                    }

                    if (localOffset == 0xFFFFFFFFu && zpos + sizeof(uint64) <= extraBuf.getCount())
                    {
                        std::memcpy(&localOffset, extraBuf.asPointer() + zpos, sizeof(uint64));
                        zpos += sizeof(uint64);
                    }
                }

                extraPos += ef.dataSize;
            }

            bool const dir = (!path.isEmpty() && (path.back() == '/' || path.back() == '\\'));

            Data::ArchiveEntry archiveEntry;
            archiveEntry.path = path;
            archiveEntry.isDirectory = dir;
            archiveEntry.isSymlink = false;
            archiveEntry.size = uncompSize;
            archiveEntry.compressedSize = compSize;
            archiveEntry.crc32 = hdr.crc32;
            archiveEntry.compressionMethod = hdr.compressionMethod;
            archiveEntry.mode = 0;
            archiveEntry.modifiedTime = TimeUtilities::dosDateTimeToTimePoint(hdr.lastModDateDos, hdr.lastModTimeDos);

            bool const isEncrypted = (hdr.generalPurposeFlags & static_cast<uint16>(GeneralPurposeFlag::Encrypted)) != 0;
            bool const isAes = (hdr.compressionMethod == static_cast<uint16>(CompressionMethod::WinZipAes));
            bool const isSupportedMethod = (hdr.compressionMethod == static_cast<uint16>(CompressionMethod::Store) ||
                                            hdr.compressionMethod == static_cast<uint16>(CompressionMethod::Deflate));

            // If CRC is zero and data descriptor is present, try to read CRC from descriptor
            if (archiveEntry.crc32 == 0 && (hdr.generalPurposeFlags & static_cast<uint16>(GeneralPurposeFlag::DataDescriptorPresent)) != 0)
            {
                auto savedPos = sourceStream.getPosition();
                sourceStream.seek(static_cast<int64>(localOffset), StreamSeekOrigin::Begin);
                LocalFileHeader lfh{};
                if (sourceStream.read(&lfh, sizeof(lfh)) == sizeof(lfh) && lfh.signature == LocalFileHeaderSignature)
                {
                    if (sourceStream.seek(lfh.fileNameLength + lfh.extraFieldLength, StreamSeekOrigin::Current))
                    {
                        int64 dataOffset = sourceStream.getPosition();
                        int64 ddPos = dataOffset + static_cast<int64>(compSize);
                        sourceStream.seek(ddPos, StreamSeekOrigin::Begin);
                        uint32 sigOrCrc = 0;
                        if (sourceStream.read(&sigOrCrc, sizeof(sigOrCrc)) == sizeof(sigOrCrc))
                        {
                            if (sigOrCrc == DataDescriptorSignature)
                            {
                                uint32 crc = 0;
                                if (sourceStream.read(&crc, sizeof(crc)) == sizeof(crc))
                                {
                                    archiveEntry.crc32 = crc;
                                }
                            }
                            else
                            {
                                archiveEntry.crc32 = sigOrCrc;
                            }
                        }
                    }
                }
                sourceStream.seek(savedPos, StreamSeekOrigin::Begin);
            }

            archive.entries.append(archiveEntry);

            if (!(isEncrypted || isAes || !isSupportedMethod))
            {
                indexByPath.emplace(
                    archiveEntry.path,
                    EntryIndex{
                        .localHeaderOffset = localOffset,
                        .compressedSize = compSize,
                        .uncompressedSize = uncompSize,
                        .crc32 = hdr.crc32,
                        .compressionMethod = hdr.compressionMethod,
                        .generalPurposeFlags = hdr.generalPurposeFlags,
                        .isDirectory = dir,
                    });
            }
        }

        return makeSuccess<Data::DecoderError>();
    }

    Vector<Data::ArchiveEntry> ZipDecoder::getEntries(String const& /*dirPath*/) const
    {
        return archive.entries;
    }

    SharedPtr<Stream> ZipDecoder::createEntryStream(String const& entryPath) const
    {
        auto iter = indexByPath.find(entryPath);
        if (iter == indexByPath.end())
        {
            return nullptr;
        }

        EntryIndex const& entryIndex = iter->second;
        if (entryIndex.isDirectory)
        {
            return Mosaic::makeShared<MemoryStream>(Vector<uint8>{});
        }

        Stream& sourceStream = *source.stream;
        sourceStream.seek(static_cast<int64>(entryIndex.localHeaderOffset), StreamSeekOrigin::Begin);

        LocalFileHeader lfh{};

        if (sourceStream.read(&lfh, sizeof(lfh)) != sizeof(lfh))
        {
            return nullptr;
        }

        if (lfh.signature != LocalFileHeaderSignature)
        {
            return nullptr;
        }

        int64 const dataOffset = static_cast<int64>(entryIndex.localHeaderOffset) + static_cast<int64>(sizeof(LocalFileHeader)) + static_cast<int64>(lfh.fileNameLength) + static_cast<int64>(lfh.extraFieldLength);

        if (entryIndex.compressionMethod == static_cast<uint16>(CompressionMethod::Store))
        {
            return Mosaic::makeShared<SubStream>(source.stream, dataOffset, static_cast<int64>(entryIndex.uncompressedSize));
        }

        if (entryIndex.compressionMethod == static_cast<uint16>(CompressionMethod::Deflate))
        {
            auto subStream = Mosaic::makeShared<SubStream>(source.stream, dataOffset, static_cast<int64>(entryIndex.compressedSize));

            return Mosaic::makeShared<DeflateDecompressStream>(
                subStream,
                0,
                static_cast<int64>(entryIndex.compressedSize),
                true,
                Optional<int64>{static_cast<int64>(entryIndex.uncompressedSize)});
        }

        if (entryIndex.compressionMethod == static_cast<uint16>(CompressionMethod::Deflate64))
        {
            return nullptr;
        }

        return nullptr;
    }

    Data::DataSource ZipDecoder::createDataSource(String const& entryPath) const
    {
        auto stream = createEntryStream(entryPath);
        if (stream == nullptr)
        {
            return {};
        }

        // Ensure seekable stream for nested decoding (inner archives often require seeks)
        if (!stream->canSeek())
        {
            Vector<uint8> bytes;
            // If length is known, reserve and read once
            int64 len = stream->getLength();
            if (len > 0)
            {
                bytes.resize(static_cast<usize>(len));
                usize readTotal = 0;
                while (readTotal < bytes.getCount())
                {
                    usize n = stream->read(bytes.asMutablePointer() + readTotal, bytes.getCount() - readTotal);

                    if (n == 0)
                    {
                        break;
                    }
                    readTotal += n;
                }
                bytes.resize(readTotal);
            }
            else
            {
                // Unknown length: stream into chunks
                Vector<uint8> chunk;
                chunk.resize(static_cast<usize>(64) * static_cast<usize>(1024));
                for (;;)
                {
                    usize prev = bytes.getCount();
                    bytes.resize(prev + chunk.getCount());
                    usize n = stream->read(bytes.asMutablePointer() + prev, chunk.getCount());

                    if (n == 0)
                    {
                        bytes.resize(prev);
                        break;
                    }
                    bytes.resize(prev + n);
                }
            }
            auto mem = Mosaic::makeShared<MemoryStream>(std::move(bytes));
            Data::DataSource dataSource;
            dataSource.stream = std::move(mem);
            return dataSource;
        }

        Data::DataSource dataSource;
        dataSource.stream = std::move(stream);
        return dataSource;
    }
}
