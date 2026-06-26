#pragma once

#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"

namespace Mosaic::Network
{
    struct MxRecord
    {
        int preference = 0;
        String exchange;
    };

    class DnsClient
    {
    public:
        static bool resolveMx(String const& domain, Vector<MxRecord>& outRecords);
    };
}
