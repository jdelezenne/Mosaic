#pragma once

#include "Mosaic/Core/Foundation.hpp"

#include <cstdint>

namespace Mosaic
{
    struct ProcessInfo
    {
        int pid = 0;
        String name;
        String execPath;
        String appPath;
        double cpuPercent = 0.0;
        std::uint64_t memoryBytes = 0;
        int parentPid = 0;
        int nice = 0;
        std::uint64_t startTimeSec = 0;
        int threadCount = 0;
        String user;
    };
}
