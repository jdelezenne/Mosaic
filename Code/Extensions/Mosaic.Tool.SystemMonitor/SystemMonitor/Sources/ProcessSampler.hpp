#pragma once

#include "ProcessTypes.hpp"

#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/Foundation.hpp"

namespace Mosaic
{
    class ProcessSampler
    {
    public:
        virtual ~ProcessSampler() = default;
        virtual bool initialize() = 0;
        virtual void finalize() = 0;
        virtual Vector<ProcessInfo> sampleProcesses() = 0;
    };

    std::unique_ptr<ProcessSampler> createProcessSampler();
}
