#pragma once

#include "Mosaic/Core/SystemInformation.hpp"

namespace Mosaic
{
    class WindowsSystemInformation final : public SystemInformation
    {
    public:
        CpuInfo getCpuInfo() const override;
        MemoryInfo getMemoryInfo() const override;
        Vector<GpuInfo> getGpus() const override;
        Vector<StorageInfo> getStorageDevices() const override;
        Vector<NetworkAdapterInfo> getNetworkAdapters() const override;
        OSInfo getOSInfo() const override;
    };
}
