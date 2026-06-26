#include "Mosaic/Core/Platform/Windows/SystemInformation.hpp"

namespace Mosaic
{
    CpuInfo WindowsSystemInformation::getCpuInfo() const
    {
        return {};
    }
    MemoryInfo WindowsSystemInformation::getMemoryInfo() const
    {
        return {};
    }
    Vector<GpuInfo> WindowsSystemInformation::getGpus() const
    {
        return {};
    }
    Vector<StorageInfo> WindowsSystemInformation::getStorageDevices() const
    {
        return {};
    }
    Vector<NetworkAdapterInfo> WindowsSystemInformation::getNetworkAdapters() const
    {
        return {};
    }
    OSInfo WindowsSystemInformation::getOSInfo() const
    {
        return {};
    }
}
