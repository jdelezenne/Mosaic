#include "MacTtsModule.hpp"

namespace Mosaic
{
    bool MacTTSModule::initialize()
    {
        return true;
    }

    void MacTTSModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::MacTTSModule, MacTTSModule)
