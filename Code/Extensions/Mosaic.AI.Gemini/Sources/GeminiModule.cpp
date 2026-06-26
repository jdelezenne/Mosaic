#include "GeminiModule.hpp"
#include "GeminiProvider.hpp"

#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

namespace Mosaic
{
    bool GeminiModule::initialize()
    {
        return true;
    }

    void GeminiModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::GeminiModule, GeminiModule)
