#pragma once

#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"

namespace Mosaic
{
    struct CpuInfo
    {
        String vendor;
        String model;
        uint32 coreCount = 0;
        uint32 threadCount = 0;
        float maxFrequencyGhz = 0.0f;
    };

    struct MemoryInfo
    {
        uint64 totalBytes = 0;
        uint64 usedBytes = 0;
        uint64 freeBytes = 0;
    };

    struct GpuInfo
    {
        String vendor;
        String model;
        String driverVersion;
        uint64 vramBytes = 0;
    };

    struct StorageInfo
    {
        String name;
        String filesystem;
        uint64 totalBytes = 0;
        uint64 freeBytes = 0;
        String mountPoint;
    };

    struct NetworkAdapterInfo
    {
        String name;
        String macAddress;
        String ipv4;
        String ipv6;
        bool isUp = false;
        bool isWireless = false;
    };

    struct OSInfo
    {
        String name;
        String version;
        String build;
    };

    struct MachineInfo
    {
        String modelName;        // e.g., "MacBook Pro"
        String modelIdentifier;  // e.g., "MacBookPro18,3"
        String modelNumber;      // marketing number if available
    };

    // Cross-platform query surface for System Information view
    class SystemInformation
    {
    public:
        virtual ~SystemInformation() = default;

        virtual CpuInfo getCpuInfo() const = 0;
        virtual MemoryInfo getMemoryInfo() const = 0;
        virtual Vector<GpuInfo> getGpus() const = 0;
        virtual Vector<StorageInfo> getStorageDevices() const = 0;
        virtual OSInfo getOSInfo() const = 0;
        virtual MachineInfo getMachineInfo() const = 0;

        // Factory
        static std::unique_ptr<SystemInformation> create();

    protected:
        SystemInformation() = default;
    };
}
