#include "LibArchiveDecoder.hpp"

#include "Mosaic/Builtins/Data/Archive.hpp"
#include "Mosaic/Data/DataSource.hpp"
#include "Mosaic/Storage/MemoryStream.hpp"
#include "Mosaic/Storage/PathUtilities.hpp"

#include <archive.h>
#include <archive_entry.h>

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(LibArchiveDecoder)

    namespace
    {
    }

    namespace
    {
        struct ArchiveHandle final
        {
            struct archive* handle = nullptr;

            ~ArchiveHandle()
            {
                if (handle != nullptr)
                {
                    archive_read_free(handle);
                }
            }
        };

        static ArchiveHandle openArchive(StringView path)
        {
            ArchiveHandle handle;
            handle.handle = archive_read_new();

            if (handle.handle == nullptr)
            {
                return handle;
            }

            archive_read_support_format_all(handle.handle);
            archive_read_support_filter_all(handle.handle);

            if (archive_read_open_filename(handle.handle, path.asPointer(), 10240) != ARCHIVE_OK)
            {
                archive_read_free(handle.handle);
                handle.handle = nullptr;
            }

            return handle;
        }

        static String getEntryPath(struct archive_entry* entry)
        {
            if (entry == nullptr)
            {
                return {};
            }

            if (char const* pathnameUtf8 = archive_entry_pathname_utf8(entry))
            {
                return String{pathnameUtf8};
            }

            if (char const* pathname = archive_entry_pathname(entry))
            {
                return String{pathname};
            }

            return {};
        }
    }

    ErrorResult<Data::DecoderError> LibArchiveDecoder::decode()
    {
        auto& source = getSource();
        if (!source.stream)
        {
            return Data::DecoderError::InvalidData;
        }
        archivePath.removeAll();
        return makeSuccess<Data::DecoderError>();
    }

    void LibArchiveDecoder::close()
    {
        archivePath.removeAll();
        archive.entries.removeAll();
    }

    Vector<Data::ArchiveEntry> LibArchiveDecoder::getEntries(String const& /*dirPath*/) const
    {
        Vector<Data::ArchiveEntry> entries;

        auto archive = openArchive(archivePath);
        if (archive.handle == nullptr)
        {
            return entries;
        }

        struct archive_entry* entry = nullptr;
        while (archive_read_next_header(archive.handle, &entry) == ARCHIVE_OK)
        {
            Data::ArchiveEntry e;
            e.path = PathUtilities::normalizePosix(getEntryPath(entry));
            mode_t const t = archive_entry_filetype(entry);
            e.isDirectory = (t == AE_IFDIR);
            la_int64_t size = archive_entry_size(entry);
            e.size = size > 0 ? static_cast<uint64>(size) : 0;
            e.compressedSize = 0;
            e.mode = static_cast<uint32>(archive_entry_perm(entry));
            e.modifiedTime = std::chrono::system_clock::from_time_t(archive_entry_mtime(entry));
            entries.emplaceLast(std::move(e));
            archive_read_data_skip(archive.handle);
        }
        return entries;
    }

    Data::Archive const* LibArchiveDecoder::getArchive() const
    {
        return &archive;
    }

    Data::DataSource LibArchiveDecoder::getEntry(String const& entryPath) const
    {
        return createDataSource(entryPath);
    }

    bool LibArchiveDecoder::readEntryData(String const& path, Vector<uint8>& data) const
    {
        auto archive = openArchive(archivePath);
        if (archive.handle == nullptr)
        {
            return false;
        }

        struct archive_entry* entry = nullptr;
        bool result = false;
        String const normalizedPath = PathUtilities::normalizePosix(path);

        while (archive_read_next_header(archive.handle, &entry) == ARCHIVE_OK)
        {
            String const entryPath = PathUtilities::normalizePosix(getEntryPath(entry));

            if (entryPath.isEmpty() || normalizedPath != entryPath)
            {
                archive_read_data_skip(archive.handle);
                continue;
            }

            if (archive_entry_filetype(entry) == AE_IFDIR)
            {
                result = false;
                break;
            }

            la_int64_t size = archive_entry_size(entry);
            data.removeAll();

            if (size > 0)
            {
                data.resize(static_cast<usize>(size));
                usize bytesWritten = 0;

                while (bytesWritten < data.getCount())
                {
                    la_ssize_t bytesRead = archive_read_data(archive.handle, data.asMutablePointer() + bytesWritten, data.getCount() - bytesWritten);

                    if (bytesRead <= 0)
                    {
                        break;
                    }

                    bytesWritten += static_cast<usize>(bytesRead);
                }

                data.resize(bytesWritten);
                result = true;
            }
            else
            {
                uint8 buffer[64 * 1024];
                la_ssize_t bytesRead = 0;

                while ((bytesRead = archive_read_data(archive.handle, buffer, sizeof(buffer))) > 0)
                {
                    usize previousSize = data.getCount();
                    data.resize(previousSize + static_cast<usize>(bytesRead));
                    std::memcpy(data.asMutablePointer() + previousSize, buffer, static_cast<usize>(bytesRead));
                }

                result = (bytesRead == 0) || (!data.isEmpty());
            }
            break;
        }

        return result;
    }

    std::shared_ptr<Stream> LibArchiveDecoder::createEntryStream(String const& path) const
    {
        Vector<uint8> data;
        if (!readEntryData(path, data))
        {
            return nullptr;
        }

        return std::make_shared<MemoryStream>(std::move(data));
    }

    Data::DataSource LibArchiveDecoder::createDataSource(String const& path) const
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
