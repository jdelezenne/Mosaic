#pragma once

#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Core/Types.hpp"

#include <chrono>

namespace Mosaic::TimeUtilities
{
    std::chrono::system_clock::time_point dosDateTimeToTimePoint(uint16 dosDate, uint16 dosTime);
    std::chrono::system_clock::time_point filetimeToTimePoint(uint64 filetime100ns);

    std::chrono::system_clock::time_point epochStringToTimePoint(String const& value);
}
