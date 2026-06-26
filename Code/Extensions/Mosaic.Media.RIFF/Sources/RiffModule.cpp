#include "RiffModule.hpp"

namespace Mosaic::Riff
{
    bool RiffModule::initialize()
    {
        return true;
    }

    void RiffModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::Riff::RiffModule, RiffModule)


