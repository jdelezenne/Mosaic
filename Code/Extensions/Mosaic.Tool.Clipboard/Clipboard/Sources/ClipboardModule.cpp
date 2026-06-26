#include "ClipboardModule.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/ViewProvider.hpp"
#include "ClipboardView.hpp"

namespace Mosaic
{
    bool ClipboardModule::initialize()
    {
        MOSAIC_LOG_DEBUG("Clipboard", "Initializing clipboard module");

        MOSAIC_WITH_REQUIRE_SERVICE(
            ProviderService,
            UI::ToolViewInfo viewInfo{
                .id = "tool.clipboard",
                .title = "Clipboard",
                .icon = "📋",
                .description = "Clipboard history viewer and manager",
                .createView = []()
        {
            return std::make_unique<ClipboardView>();
        }};

            service->registerProvider<UI::ViewProvider>(this, viewInfo);
        );

        MOSAIC_LOG_INFO("Clipboard", "Clipboard module initialized successfully");
        return true;
    }

    void ClipboardModule::finalize()
    {
        MOSAIC_LOG_DEBUG("Clipboard", "Finalizing clipboard module");
    }
}

MOSAIC_MODULE(Mosaic::ClipboardModule, ClipboardModule)


