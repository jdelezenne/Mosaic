#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Core/TypeInfo/TypeInfo.hpp"
#include "Mosaic/Core/Types.hpp"

#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_PRIMITIVE(bool)
    MOSAIC_REGISTER_TYPE_PRIMITIVE(char)
    MOSAIC_REGISTER_TYPE_PRIMITIVE(int8)
    MOSAIC_REGISTER_TYPE_PRIMITIVE(uint8)
    MOSAIC_REGISTER_TYPE_PRIMITIVE(int16)
    MOSAIC_REGISTER_TYPE_PRIMITIVE(uint16)
    MOSAIC_REGISTER_TYPE_PRIMITIVE(int32)
    MOSAIC_REGISTER_TYPE_PRIMITIVE(uint32)
    MOSAIC_REGISTER_TYPE_PRIMITIVE(int64)
    MOSAIC_REGISTER_TYPE_PRIMITIVE(uint64)
    MOSAIC_REGISTER_TYPE_PRIMITIVE(usize)
    MOSAIC_REGISTER_TYPE_PRIMITIVE(isize)
    MOSAIC_REGISTER_TYPE_PRIMITIVE(intptr)
    MOSAIC_REGISTER_TYPE_PRIMITIVE(uintptr)
    MOSAIC_REGISTER_TYPE_PRIMITIVE(byte)
    MOSAIC_REGISTER_TYPE_PRIMITIVE(float)
    MOSAIC_REGISTER_TYPE_PRIMITIVE(double)
    MOSAIC_REGISTER_TYPE_PRIMITIVE(wchar_t)

    MOSAIC_REGISTER_TYPE_PRIMITIVE(Ark::String)
    MOSAIC_REGISTER_TYPE_PRIMITIVE(std::chrono::system_clock::time_point)

    namespace
    {
        String formatTimePoint(std::chrono::system_clock::time_point const& timePoint)
        {
            auto time = std::chrono::system_clock::to_time_t(timePoint);
            
            std::tm tm;
#if defined(_WIN32)
            localtime_s(&tm, &time);
#else
            localtime_r(&time, &tm);
#endif
            
            std::ostringstream oss;
            oss << std::put_time(&tm, "%Y-%m-%d %H:%M:%S");
            return String(oss.str());
        }
    }

    MOSAIC_REGISTER_TYPE_TOSTRING(std::chrono::system_clock::time_point, [](auto const& tp) -> String
    {
        return formatTimePoint(tp);
    });
}
