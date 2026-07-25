#include "Mosaic/Builtins/Data/Image.hpp"
#include "Ark/Collections/ByteOrder.hpp"
#include "Mosaic/Data/DataSource.hpp"
#include "Mosaic/Data/DataType.hpp"

namespace Mosaic::Ico
{
    inline bool isIco(uint8 const* p, usize n)
    {
        if (n < 6)
        {
            return false;
        }

        Ark::Collections::Slice<uint8 const> const bytes(p, n);
        uint16 const rsv = Ark::ByteSwap::loadUInt16LE(bytes.subslice(0));
        uint16 const typ = Ark::ByteSwap::loadUInt16LE(bytes.subslice(2));
        uint16 const cnt = Ark::ByteSwap::loadUInt16LE(bytes.subslice(4));

        return (rsv == 0 && (typ == 1 || typ == 2) && cnt > 0);
    }

    inline Optional<Data::DataType> detectIcoImage(Data::DataSource& source)
    {
        uint8 header[6] = {};
        usize const size = source.stream->read(header, sizeof(header));

        if (size < sizeof(header))
        {
            return nilOption;
        }

        if (!isIco(header, sizeof(header)))
        {
            return nilOption;
        }

        uint16 const type = Ark::ByteSwap::loadUInt16LE(Ark::Collections::Slice<uint8 const>(header).subslice(2));

        if (type == 1u)
        {
            return Data::DataType{
                .typeId = MOSAIC_TYPE_ID(Mosaic::Data::Image),
                .extension = "ico",
                .mime = "image/vnd.microsoft.icon",
                .uti = "com.microsoft.ico",
            };
        }

        if (type == 2u)
        {
            return Data::DataType{
                .typeId = MOSAIC_TYPE_ID(Mosaic::Data::Image),
                .extension = "cur",
                .mime = "image/x-icon",
                .uti = "com.microsoft.cur",
            };
        }

        return nilOption;
    }
}
