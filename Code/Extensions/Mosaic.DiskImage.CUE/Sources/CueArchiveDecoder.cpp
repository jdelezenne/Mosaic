#include "CueArchiveDecoder.hpp"
#include "IsoArchiveDecoder.hpp"

#include "Mosaic/Builtins/Data/Archive.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Data/DataSource.hpp"
#include "Mosaic/Storage/FileStream.hpp"
#include "Mosaic/Storage/MemoryStream.hpp"
#include "Mosaic/Storage/Stream.hpp"
#include "Mosaic/Storage/SubStream.hpp"

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(CueArchiveDecoder)

    namespace
    {
        static String filePathFromLocation(Data::ResourceLocation const& location)
        {
            if (location.kind == Data::ResourceKind::File)
            {
                return std::get<Data::FileLocation>(location.value).absolutePath;
            }
            return {};
        }

        static void parseCueForOffset(String const& path, String& outImage, uint64& outOffset, uint32& outSector)
        {
            outImage = path;
            outOffset = 0;
            outSector = 2048;
            bool const isCue = path.getCount() >= 4 && (path.substring(path.getCount() - 4) == ".cue" || path.substring(path.getCount() - 4) == ".CUE");
            if (!isCue)
            {
                return;
            }
            FileStream fs;
            if (!fs.open(path, FileMode::Read))
            {
                return;
            }

            String text;
            text.resize(static_cast<size_t>(fs.getLength()));
            fs.read(text.asMutablePointer(), text.getCount());
            String directory;
            size_t slash = path.findLastOf('/');
            if (slash != String::InvalidIndex)
                directory = path.substring(0, slash + 1);
            String currentFile;
            uint64 currentLba = 0;
            uint32 currentSectorBytes = 2352;
            size_t pos = 0;
            while (pos < text.getCount())
            {
                size_t lineEnd = text.findFirstOf('\n', pos);
                if (lineEnd == String::InvalidIndex)
                    lineEnd = text.getCount();
                String line = text.substring(pos, lineEnd - pos);
                pos = lineEnd + 1;
                if (!line.isEmpty() && line.back() == '\r')
                    line.removeLast();
                if (line.findLast("FILE", 0) == 0)
                {
                    size_t q1 = line.findFirstOf('"');
                    size_t q2 = line.findFirstOf('"', q1 + 1);

                    if (q1 != String::InvalidIndex && q2 != String::InvalidIndex && q2 > q1)
                    {
                        currentFile = directory + line.substring(q1 + 1, q2 - q1 - 1);
                        currentLba = 0;
                    }
                }
                else if (line.findLast("TRACK", 0) == 0)
                {
                    if (line.findFirst("MODE1/2048") != String::InvalidIndex)
                    {
                        outImage = currentFile.isEmpty() ? path : currentFile;
                        outSector = 2048;
                        currentSectorBytes = 2048;
                    }
                }
                else if (line.findLast("INDEX 01", 0) == 0)
                {
                    int mm = 0, ss = 0, ff = 0;

                    if (std::sscanf(line.asPointer(), "INDEX 01 %d:%d:%d", &mm, &ss, &ff) == 3)
                    {
                        currentLba = static_cast<uint64>(mm) * 60ull * 75ull + static_cast<uint64>(ss) * 75ull + static_cast<uint64>(ff);
                        outOffset = currentLba * static_cast<uint64>(currentSectorBytes);
                    }
                }
            }
        }

        static bool openIsoFromCue(String const& cueOrImagePath, IsoArchiveDecoder& iso)
        {
            String image = cueOrImagePath;
            uint64 baseOffset = 0;
            uint32 sectorBytes = 2048;
            parseCueForOffset(cueOrImagePath, image, baseOffset, sectorBytes);

            auto base = std::make_shared<FileStream>();
            if (!base->open(image, FileMode::Read))
            {
                return false;
            }

            auto sub = std::make_shared<SubStream>(base, static_cast<int64>(baseOffset), static_cast<int64>(base->getLength() - static_cast<int64>(baseOffset)));
            Data::DataSource ds;
            ds.stream = sub;
            if (iso.initialize(std::move(ds)).isError())
            {
                return false;
            }
            return !iso.decode().isError();
        }
    }

    ErrorResult<Data::DecoderError> CueArchiveDecoder::decode()
    {
        auto& source = getSource();
        cueOrImagePath = filePathFromLocation(source.location);
        if (cueOrImagePath.isEmpty())
        {
            return Data::DecoderError::InvalidData;
        }

        IsoArchiveDecoder iso;
        if (!openIsoFromCue(cueOrImagePath, iso))
        {
            return Data::DecoderError::InvalidData;
        }

        archive.entries = iso.getEntries();
        iso.close();
        return makeSuccess<Data::DecoderError>();
    }

    void CueArchiveDecoder::close()
    {
        cueOrImagePath.removeAll();
        archive.entries.removeAll();
    }

    Data::Archive const* CueArchiveDecoder::getArchive() const
    {
        return &archive;
    }

    Data::DataSource CueArchiveDecoder::getEntry(String const& entryPath) const
    {
        return createDataSource(entryPath);
    }

    Vector<Data::ArchiveEntry> CueArchiveDecoder::getEntries(String const& /*dirPath*/) const
    {
        if (!archive.entries.isEmpty())
        {
            return archive.entries;
        }

        IsoArchiveDecoder iso;
        if (!openIsoFromCue(cueOrImagePath, iso))
        {
            return {};
        }
        auto entries = iso.getEntries();
        iso.close();
        return entries;
    }

    bool CueArchiveDecoder::readEntryData(String const& entryPath, Vector<uint8>& out) const
    {
        IsoArchiveDecoder iso;
        if (!openIsoFromCue(cueOrImagePath, iso))
        {
            return false;
        }
        bool ok = iso.readEntryData(entryPath, out);
        iso.close();
        return ok;
    }

    SharedPtr<Stream> CueArchiveDecoder::createEntryStream(String const& entryPath) const
    {
        Vector<uint8> data;
        if (!readEntryData(entryPath, data))
        {
            return nullptr;
        }
        return std::make_shared<MemoryStream>(std::move(data));
    }

    Data::DataSource CueArchiveDecoder::createDataSource(String const& entryPath) const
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
