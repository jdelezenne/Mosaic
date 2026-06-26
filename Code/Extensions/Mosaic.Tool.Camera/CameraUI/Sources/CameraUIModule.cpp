#include "CameraUIModule.hpp"
#include "CameraView.hpp"

#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/ViewProvider.hpp"

namespace Mosaic
{
    bool CameraUIModule::initialize()
    {
        MOSAIC_WITH_REQUIRE_SERVICE(
            ProviderService,
            UI::ToolViewInfo viewInfo{
                .id = "tool.camera",
                .title = "Camera",
                .icon = "📷",
                .description = "Use the camera to take photos",
                .createView = []()
                {
                    return std::make_unique<CameraView>();
                },
            };

            service->registerProvider<UI::ViewProvider>(this, viewInfo); //
        );
        return true;
    }

    void CameraUIModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::CameraUIModule, CameraUIModule)
