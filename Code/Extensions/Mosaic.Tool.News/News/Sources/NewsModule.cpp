#include "NewsModule.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/ViewProvider.hpp"
#include "NewsView.hpp"

namespace Mosaic
{
    bool NewsModule::initialize()
    {
        MOSAIC_LOG_DEBUG("News", "Initializing news module");

        MOSAIC_WITH_REQUIRE_SERVICE(
            ProviderService,
            UI::ToolViewInfo viewInfo{
                .id = "tool.news",
                .title = "News",
                .icon = "📰",
                .description = "Top headlines and articles with filters for language, time, and region",
                .createView = []()
        {
            return std::make_unique<NewsView>();
        }};

            service->registerProvider<UI::ViewProvider>(this, viewInfo);
        );

        MOSAIC_LOG_INFO("News", "News module initialized successfully");
        return true;
    }

    void NewsModule::finalize()
    {
        MOSAIC_LOG_DEBUG("News", "Finalizing news module");
    }
}

MOSAIC_MODULE(Mosaic::NewsModule, NewsModule)


