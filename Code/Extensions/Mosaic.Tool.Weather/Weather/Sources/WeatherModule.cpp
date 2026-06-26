#include "WeatherModule.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/ViewProvider.hpp"
#include "WeatherView.hpp"

namespace Mosaic
{
    bool WeatherModule::initialize()
    {
        MOSAIC_LOG_DEBUG("Weather", "Initializing weather module");

        MOSAIC_WITH_REQUIRE_SERVICE(
            ProviderService,
            UI::ToolViewInfo viewInfo{
                .id = "tool.weather",
                .title = "Weather",
                .icon = "🌤️",
                .description = "Weather information with current conditions, forecasts, and weather data",
                .createView = []()
        {
            return std::make_unique<WeatherView>();
        }};

            service->registerProvider<UI::ViewProvider>(this, viewInfo););

        MOSAIC_LOG_INFO("Weather", "Weather module initialized successfully");
        return true;
    }

    void WeatherModule::finalize()
    {
        MOSAIC_LOG_DEBUG("Weather", "Finalizing weather module");
    }
}

MOSAIC_MODULE(Mosaic::WeatherModule, WeatherModule)
