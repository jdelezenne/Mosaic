#pragma once

#include "Mosaic/Core/Types.hpp"

namespace Mosaic::Archive::Tar
{
    constexpr usize TarBlockSize = 512;

    enum class TypeFlag : uint8
    {
        RegularOld = '\0',
        Regular = '0',
        HardLink = '1',
        SymLink = '2',
        CharSpecial = '3',
        BlockSpecial = '4',
        Directory = '5',
        Fifo = '6',
        Contiguous = '7',
        GlobalExtendedHeader = 'g',
        ExtendedHeader = 'x',
        SparseOld = 'S',
        LongName = 'L',
        LongLink = 'K',
        PaxGlobal = 'g',
        PaxExtended = 'x',
    };

#pragma pack(push, 1)

    struct Header
    {
        char name[100];
        char mode[8];
        char uid[8];
        char gid[8];
        char size[12];
        char mtime[12];
        char chksum[8];
        char typeflag;
        char linkname[100];
        char magic[6];
        char version[2];
        char uname[32];
        char gname[32];
        char devmajor[8];
        char devminor[8];
        char prefix[155];
        char pad[12];
    };

#pragma pack(pop)

    static_assert(sizeof(Header) == TarBlockSize);
}


