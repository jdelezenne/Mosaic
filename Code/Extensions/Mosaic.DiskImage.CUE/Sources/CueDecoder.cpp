#include "CueDecoder.hpp"

#include "Mosaic/Builtins/Data/DiskImage.hpp"
#include "Mosaic/Data/DataSource.hpp"
#include "Mosaic/Storage/FileStream.hpp"
#include "Mosaic/Storage/SubStream.hpp"

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(CueDecoder)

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
    }

    ErrorResult<Data::DecoderError> CueDecoder::decode()
    {
        auto& source = getSource();
        cueOrImagePath = filePathFromLocation(source.location);
        if (cueOrImagePath.isEmpty())
        {
            return Data::DecoderError::InvalidData;
        }
        resolvedImagePath = cueOrImagePath;
        dataTrackOffsetBytes = 0;
        dataSectorSize = 2048;
        return makeSuccess<Data::DecoderError>();
    }

    void CueDecoder::close()
    {
        cueOrImagePath.removeAll();
    }

    Vector<Data::DiskTrack> CueDecoder::getTracks() const
    {
        Vector<Data::DiskTrack> tracks;
        FileStream fs;
        if (!fs.open(cueOrImagePath, FileMode::Read))
        {
            return tracks;
        }
        // If file is .cue, parse descriptor and find first data track
        bool const isCue = cueOrImagePath.getCount() >= 4 && (cueOrImagePath.substring(cueOrImagePath.getCount() - 4) == ".cue" || cueOrImagePath.substring(cueOrImagePath.getCount() - 4) == ".CUE");
        if (isCue)
        {
            fs.seek(0, StreamSeekOrigin::Begin);
            String text;
            text.resize(static_cast<size_t>(fs.getLength()));
            fs.read(text.asMutablePointer(), text.getCount());
            String directory;
            {
                size_t slash = cueOrImagePath.findLastOf('/');
                if (slash != String::InvalidIndex)
                {
                    directory = cueOrImagePath.substring(0, slash + 1);
                }
            }

            String currentFile;
            uint64 currentLba = 0;
            uint32 currentSectorBytes = 2352; // default BIN raw; set to 2048 for MODE1/2048
            size_t pos = 0;
            uint32 trackNumber = 0;
            (void)trackNumber;
            while (pos < text.getCount())
            {
                size_t lineEnd = text.findFirstOf('\n', pos);
                if (lineEnd == String::InvalidIndex)
                    lineEnd = text.getCount();
                String line = text.substring(pos, lineEnd - pos);
                pos = lineEnd + 1;
                // Trim CR
                if (!line.isEmpty() && line.back() == '\r')
                {
                    line.removeLast();
                }
                // FILE "name" BINARY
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
                // TRACK nn MODE1/2048 or AUDIO
                else if (line.findLast("TRACK", 0) == 0)
                {
                    ++trackNumber;

                    if (line.findFirst("MODE1/2048") != String::InvalidIndex)
                    {
                        resolvedImagePath = currentFile.isEmpty() ? cueOrImagePath : currentFile;
                        dataSectorSize = 2048;
                        currentSectorBytes = 2048;
                    }
                    else
                    {
                        // AUDIO or other; skip for DiskTrack list
                        continue;
                    }
                }
                // INDEX 01 mm:ss:ff => set start LBA for track
                else if (line.findLast("INDEX 01", 0) == 0)
                {
                    int mm = 0, ss = 0, ff = 0;

                    if (std::sscanf(line.asPointer(), "INDEX 01 %d:%d:%d", &mm, &ss, &ff) == 3)
                    {
                        currentLba = static_cast<uint64>(mm) * 60ull * 75ull + static_cast<uint64>(ss) * 75ull + static_cast<uint64>(ff);
                        dataTrackOffsetBytes = currentLba * static_cast<uint64>(currentSectorBytes);
                    }
                }
            }
        }
        FileStream imageBuffer;
        if (!imageBuffer.open(resolvedImagePath, FileMode::Read))
        {
            return tracks;
        }

        uint64 const fileSize = static_cast<uint64>(imageBuffer.getLength());
        uint64 const payload = (dataTrackOffsetBytes < fileSize) ? (fileSize - dataTrackOffsetBytes) : 0;
        uint64 const sectors = payload / dataSectorSize;
        tracks.append(Data::DiskTrack{
            .number = 1,
            .type = Data::DiskTrackType::Data,
            .sectorSize = dataSectorSize,
            .sectorCount = sectors,
        });
        return tracks;
    }

    SharedPtr<Stream> CueDecoder::createTrackStream(uint32 trackNumber) const
    {
        if (trackNumber != 1)
        {
            return nullptr;
        }
        auto file = std::make_shared<FileStream>();
        if (!file->open(resolvedImagePath, FileMode::Read))
        {
            return nullptr;
        }

        if (dataTrackOffsetBytes == 0)
        {
            return file;
        }
        return std::make_shared<SubStream>(file, static_cast<int64>(dataTrackOffsetBytes), static_cast<int64>(file->getLength() - dataTrackOffsetBytes));
    }
}
