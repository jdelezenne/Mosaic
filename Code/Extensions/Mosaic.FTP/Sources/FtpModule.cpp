#include "FtpModule.hpp"
#include "FtpView.hpp"

#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/ViewProvider.hpp"

namespace Mosaic
{
    bool FtpModule::initialize()
    {
        MOSAIC_WITH_REQUIRE_SERVICE(
            ProviderService,
            UI::ToolViewInfo viewInfo{
                .id = "tool.ftp",
                .title = "FTP",
                .icon = "🌐",
                .description = "FTP client",
                .createView = []()
        {
            return std::make_unique<FtpView>();
        }};

            service->registerProvider<UI::ViewProvider>(this, viewInfo);
            ;);
        return true;
    }

    void FtpModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::FtpModule, FTP)


