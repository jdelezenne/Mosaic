#include "TtsModule.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "PcmTtsProvider.hpp"

namespace Mosaic
{
    bool TTSModule::initialize()
    {
        return true;
    }

    void TTSModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::TTSModule, TTSModule)
