#pragma once

#include "Mosaic/Core/Foundation.hpp"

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
