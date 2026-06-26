#include "OpenAIModule.hpp"
#include "OpenAIProvider.hpp"

#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

namespace Mosaic
{
    bool OpenAIModule::initialize()
    {
        return true;
    }

    void OpenAIModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::OpenAIModule, OpenAIModule)
