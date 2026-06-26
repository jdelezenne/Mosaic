#include "LlmModule.hpp"
#include "LlmProvider.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

namespace Mosaic
{
    bool LLMModule::initialize()
    {
        auto* providerService = tryGetService<ProviderService>();
        if (providerService == nullptr)
        {
            return false;
        }

        // Register the abstract LLM provider interface
        // providerService->registerAbstractProviderType<LlmProvider>();
        return true;
    }

    void LLMModule::finalize()
    {
        // Provider service handles cleanup automatically
    }
}

MOSAIC_MODULE(Mosaic::LLMModule, LLMModule)
