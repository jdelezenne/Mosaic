#include "Mosaic/Core/TimeUtilities.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Core/StringUtilities.hpp"

#include <chrono>
#include <ctime>

namespace Mosaic::TimeUtilities
{
    std::chrono::system_clock::time_point dosDateTimeToTimePoint(uint16 dosDate, uint16 dosTime)
    {
        int const year = ((dosDate >> 9) & 0x7F) + 1980;
        int const month = ((dosDate >> 5) & 0x0F);
        int const day = (dosDate & 0x1F);
        int const hour = ((dosTime >> 11) & 0x1F);
        int const minute = ((dosTime >> 5) & 0x3F);
        int const second = (dosTime & 0x1F) * 2;

        std::tm t{};
        t.tm_year = year - 1900;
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
        return std::chrono::system_clock::from_time_t(tt);
    }

    std::chrono::system_clock::time_point filetimeToTimePoint(uint64 filetime100ns)
    {
        constexpr uint64 EpochDifference100ns = 116444736000000000ULL; // 1601->1970
        if (filetime100ns < EpochDifference100ns)
        {
            return {};
        }

        uint64 const unix100ns = filetime100ns - EpochDifference100ns;
        std::time_t const secs = static_cast<std::time_t>(unix100ns / 10000000ULL);
        return std::chrono::system_clock::from_time_t(secs);
    }

    std::chrono::system_clock::time_point epochStringToTimePoint(String const& value)
    {
        long long sec = 0;
        long long nsec = 0;
        size_t const dot = value.findFirstOf('.');
        String const secStr = (dot == String::InvalidIndex) ? String(value) : String(value.substring(0, dot));
        String fracStr = (dot == String::InvalidIndex) ? String() : String(value.substring(dot + 1));
        bool neg = false;
        if (!secStr.isEmpty() && secStr[0] == '-')
        {
            neg = true;
        }

        if (auto parsedSec = StringUtilities::tryParseInt64(secStr))
        {
            sec = static_cast<long long>(parsedSec.getValue());
        }
        else
        {
            return {};
        }

        if (!fracStr.isEmpty())
        {
            if (fracStr.getCount() > 9)
            {
                fracStr.resize(9);
            }
            while (fracStr.getCount() < 9)
            {
                fracStr.append('0');
            }

            if (auto parsedFrac = StringUtilities::tryParseInt64(fracStr))
            {
                nsec = static_cast<long long>(parsedFrac.getValue());
            }
            else
            {
                nsec = 0;
            }
        }

        if (neg && nsec != 0)
        {
            sec -= 1;
            nsec = 1000000000 - nsec;
        }
        auto mixed = std::chrono::seconds(sec) + std::chrono::nanoseconds(nsec);
        return std::chrono::system_clock::time_point(std::chrono::duration_cast<std::chrono::system_clock::duration>(mixed));
    }
}
