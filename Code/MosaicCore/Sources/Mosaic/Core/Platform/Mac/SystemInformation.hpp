#pragma once

#include "Mosaic/Core/SystemInformation.hpp"

namespace Mosaic
{
    class MacSystemInformation final : public SystemInformation
    {
    public:
        CpuInfo getCpuInfo() const override;
        MemoryInfo getMemoryInfo() const override;
        Vector<GpuInfo> getGpus() const override;
        Vector<StorageInfo> getStorageDevices() const override;
        OSInfo getOSInfo() const override;
        MachineInfo getMachineInfo() const override;
    };
}
