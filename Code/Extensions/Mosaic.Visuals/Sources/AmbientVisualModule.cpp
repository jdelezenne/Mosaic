#include "AmbientVisualModule.hpp"
#include "AmbientVisualProvider.hpp"
#include "AmbientVisualService.hpp"
#include "AmbientVisualSettingsRenderer.hpp"

#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/SettingsRendererProvider.hpp"

namespace Mosaic
{
    bool AmbientVisualModule::initialize()
    {
        ServiceContainer::get().registerService<VisualService>(Mosaic::makeUnique<AmbientVisualService>());

        auto& ambientVisualService = getService<AmbientVisualService>();
        if (!ambientVisualService.initialize())
        {
            MOSAIC_LOG_ERROR("AmbientVisualModule", "Failed to initialize AmbientVisualService");
            return false;
        }

        auto& service = getService<ProviderService>();

        Vector<UI::SettingsRendererInfo> infos;
        infos.append({"ambientVisualMode", UI::AmbientVisualSettingsRenderer::renderAmbientVisualMode});
        infos.append({"ambientVisualSelection", UI::AmbientVisualSettingsRenderer::renderAmbientVisualSelection});
        service.registerProvider<UI::SettingsRendererProvider>(this, std::move(infos));

        return true;
    }

    void AmbientVisualModule::finalize()
    {
        auto& ambientVisualService = getService<AmbientVisualService>();
        ambientVisualService.finalize();

        ServiceContainer::get().unregisterService<VisualService>();
    }
}

MOSAIC_MODULE(Mosaic::AmbientVisualModule, AmbientVisualModule)
