#include "PythonUIModule.hpp"

#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/ViewProvider.hpp"

#include "PythonConsoleView.hpp"

namespace Mosaic
{
    bool PythonUIModule::initialize()
    {
        MOSAIC_REQUIRE_SERVICE(providerService, ProviderService);

        UI::ToolViewInfo viewInfo{
            .id = "tool.python",
            .title = "Python",
            .icon = "🐍",
            .description = "Python console and editor",
            .createView = []()
            {
                return std::make_unique<PythonConsoleView>();
            }};
        providerService.registerProvider<UI::ViewProvider>(this, viewInfo);
        return true;
    }

    void PythonUIModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::PythonUIModule, PythonUIModule)
