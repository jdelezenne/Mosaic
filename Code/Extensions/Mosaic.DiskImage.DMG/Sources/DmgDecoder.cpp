#include "DmgDecoder.hpp"
#include "UdifStream.hpp"

#include "Mosaic/Builtins/Data/DiskImage.hpp"
#include "Mosaic/Data/DataSource.hpp"

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(DmgDecoder)

    void DmgDecoder::detectFileSystemAndSectorSize()
    {
        if (sourceStream == nullptr)
        {
            return;
        }

        Stream& s = *sourceStream;
        int64 const originalPos = s.getPosition();
        s.seek(0, StreamSeekOrigin::Begin);

        uint8 header[4096]{};
        size_t const readSize = static_cast<size_t>(std::min<int64>(static_cast<int64>(sizeof(header)), s.getLength()));
        if (readSize > 0)
        {
            s.read(header, readSize);
        }

        // Default
        detectedSectorSize = 512;

        // ISO9660 check (unlikely for DMG, but harmless): "CD001" at 0x8001
        if (s.getLength() >= 0x8001 + 5)
        {
            // ensure header has enough; if not, read directly at offset
            bool hasCd001 = false;
            if (readSize >= 0x8001 + 5)
            {
                hasCd001 = std::memcmp(header + 0x8001, "CD001", 5) == 0;
            }
            else
            {
                s.seek(0x8001, StreamSeekOrigin::Begin);
                char sig[5];
                hasCd001 = s.read(sig, 5) == 5 && std::memcmp(sig, "CD001", 5) == 0;
            }

            if (hasCd001)
            {
                detectedSectorSize = 2048;
            }
        }

        // GPT header at LBA 1: signature "EFI PART" at offset 512
        if (s.getLength() >= 512 + 8)
        {
            bool gpt = false;
            if (readSize >= 512 + 8)
            {
                gpt = std::memcmp(header + 512, "EFI PART", 8) == 0;
            }
            else
            {
                s.seek(512, StreamSeekOrigin::Begin);
                char sig[8];
                gpt = s.read(sig, 8) == 8 && std::memcmp(sig, "EFI PART", 8) == 0;
            }

            if (gpt)
            {
                detectedSectorSize = 512;
            }
        }

        // HFS+ volume header at offset 1024 with signature 'H+' or 'HX'
        if (s.getLength() >= 1024 + 2)
        {
            bool hfsPlus = false;
            if (readSize >= 1024 + 2)
            {
                hfsPlus = (header[1024] == 'H' && (header[1025] == '+' || header[1025] == 'X'));
            }
            else
            {
                s.seek(1024, StreamSeekOrigin::Begin);
                char sig[2];
                hfsPlus = s.read(sig, 2) == 2 && sig[0] == 'H' && (sig[1] == '+' || sig[1] == 'X');
            }

            if (hfsPlus)
            {
                detectedSectorSize = 512;
            }
        }

        s.seek(originalPos, StreamSeekOrigin::Begin);
    }

    ErrorResult<Data::DecoderError> DmgDecoder::decode()
    {
        auto& source = getSource();
        sourceStream = source.stream;
        if (sourceStream == nullptr)
        {
            return Data::DecoderError::InvalidData;
        }
        detectFileSystemAndSectorSize();
        return makeSuccess<Data::DecoderError>();
    }

    void DmgDecoder::close()
    {
        sourceStream.reset();
    }

    Vector<Data::DiskTrack> DmgDecoder::getTracks() const
    {
        if (sourceStream == nullptr)
        {
            return {};
        }

        uint64 const fileSize = static_cast<uint64>(sourceStream->getLength());
        uint32 const sectorSize = detectedSectorSize;
        uint64 const sectors = sectorSize != 0 ? (fileSize / sectorSize) : 0ULL;

        return {
            Data::DiskTrack{
                .number = 1,
                .type = Data::DiskTrackType::Data,
                .sectorSize = sectorSize,
                .sectorCount = sectors,
            },
        };
    }

    SharedPtr<Stream> DmgDecoder::createTrackStream(uint32 trackNumber) const
    {
        if (trackNumber != 1)
        {
            return nullptr;
        }

        // Wrap DMG UDIF if supported; otherwise return base stream
        if (sourceStream != nullptr)
        {
            if (auto udif = UdifStream::createIfSupported(sourceStream))
            {
                return udif;
            }
        }

        return sourceStream;
    }
}
