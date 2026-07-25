#pragma once

#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/UI/ImageCache.hpp"
#include "Mosaic/UI/ToolView.hpp"
#include "WeatherData.hpp"
#include "WeatherService.hpp"

namespace Mosaic
{
    class WeatherView final : public UI::ToolView
    {
    private:
        std::unique_ptr<WeatherService> weatherService;
        std::unique_ptr<ImageCache> imageCache;

        // UI state
        bool showHourlyForecast = true;
        bool showDailyForecast = true;
        bool showWeatherMap = false;
        String locationInput;
        bool showLocationInput = false;

        // Display settings
        bool showFeelsLike = true;
        bool showWindInfo = true;
        bool showHumidity = true;
        bool showPressure = true;
        bool showVisibility = true;
        bool showUVIndex = true;
        bool showCurrentConditions = true;
        bool showWeatherDetails = true;
        bool showWeatherAlerts = true;

        // UI layout constants
        static constexpr float CurrentWeatherHeight = 200.0f;
        static constexpr float ForecastItemHeight = 40.0f;
        static constexpr float WeatherCardPadding = 12.0f;
        static constexpr float SectionSpacing = 16.0f;
        static constexpr float MinWindowWidth = 320.0f;
        static constexpr float DefaultWindowWidth = 400.0f;

        // Animation state
        float temperatureAnimationValue = 0.0f;
        std::chrono::system_clock::time_point lastAnimationUpdate;

        // Weather icon paths for image support
        HashMap<WeatherCondition, String> weatherIconPaths;

    public:
        WeatherView();
        ~WeatherView() override;

        bool initialize() override;
        void finalize() override;
        protected:
    void renderContent() override;

    private:
        // Main rendering sections
        void renderCurrentWeather();
        void renderLocationHeader();

        void renderCurrentConditions();
        void renderWeatherDetails();
        void renderHourlyForecast();
        void renderDailyForecast();
        void renderWeatherAlerts();

        // UI components
        void renderWeatherIcon(WeatherCondition condition, ImVec2 const& size);
        void renderTemperatureDisplay(double temperature, TemperatureUnit unit, ImVec2 const& size);
        void renderWindCompass(double direction, double speed);
        void renderUVMeter(double uvIndex);
        void renderPrecipitationChart(Vector<HourlyWeather> const& hourlyData);

        // Interactive elements
        void renderLocationInput();
        void renderRefreshButton();
        void renderSettingsButton();
        void renderUnitsSelector();

        // Data formatting helpers
        String formatCurrentTime() const;
        void initializeWeatherIcons();
        void preloadWeatherIcons();
        String formatUpdateTime() const;
        String formatHourlyTime(std::chrono::system_clock::time_point const& time) const;
        String formatDailyDate(std::chrono::system_clock::time_point const& date) const;

        // Weather condition helpers
        ImVec4 getConditionBackgroundColor(WeatherCondition condition) const;
        String getConditionDescription(WeatherCondition condition) const;

        // Layout helpers
        void calculateOptimalLayout();
        ImVec2 getContentSize() const;

        // Settings management
        void loadSettings();
        void saveSettings();
        void onSettingsChanged();

        // Weather service callbacks
        void onWeatherDataUpdated(WeatherData const& data);
        void onWeatherLoadingChanged(bool isLoading);
        void onWeatherError(String const& error);

        // Animation helpers
        void updateAnimations();
        float easeInOut(float t) const;

        // Input validation
        bool isValidLocation(String const& location) const;
        void processLocationInput();
    };
}
