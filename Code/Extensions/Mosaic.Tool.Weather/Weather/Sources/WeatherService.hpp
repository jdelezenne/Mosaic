#pragma once

#include "Mosaic/Core/Common.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "WeatherData.hpp"

#include <atomic>
#include <future>

namespace Mosaic
{
    class WeatherService final
    {
    private:
        WeatherData currentData;
        bool isLoading = false;
        String currentLocation = "auto";

        // Units
        TemperatureUnit temperatureUnit = TemperatureUnit::Celsius;
        WindSpeedUnit windSpeedUnit = WindSpeedUnit::KilometersPerHour;
        PressureUnit pressureUnit = PressureUnit::Hectopascals;

        // Update settings
        int refreshIntervalMinutes = 30;
        std::chrono::system_clock::time_point lastUpdate;

        // Callbacks
        WeatherDataCallback dataCallback;
        WeatherLoadingCallback loadingCallback;
        WeatherErrorCallback errorCallback;

        // Background fetching
        std::future<void> fetchTask;
        std::atomic<bool> shouldStop{false};

    public:
        WeatherService();
        ~WeatherService();

        MOSAIC_NON_COPYABLE_NON_MOVABLE(WeatherService);

        // Initialization
        bool initialize();
        void finalize();

        // Data access
        WeatherData const& getCurrentData() const
        {
            return currentData;
        }
        bool getIsLoading() const
        {
            return isLoading;
        }
        bool hasValidData() const
        {
            return currentData.isValid;
        }

        // Location management
        void setLocation(String const& location);
        String const& getCurrentLocation() const
        {
            return currentLocation;
        }

        // Units
        void setTemperatureUnit(TemperatureUnit unit);
        void setWindSpeedUnit(WindSpeedUnit unit);
        void setPressureUnit(PressureUnit unit);
        TemperatureUnit getTemperatureUnit() const
        {
            return temperatureUnit;
        }
        WindSpeedUnit getWindSpeedUnit() const
        {
            return windSpeedUnit;
        }
        PressureUnit getPressureUnit() const
        {
            return pressureUnit;
        }

        // Update settings
        void setRefreshInterval(int minutes);
        int getRefreshInterval() const
        {
            return refreshIntervalMinutes;
        }

        // Manual refresh
        void refreshWeatherData();
        bool needsRefresh() const;

        // Callbacks
        void setDataCallback(WeatherDataCallback callback);
        void setLoadingCallback(WeatherLoadingCallback callback);
        void setErrorCallback(WeatherErrorCallback callback);

        // Location detection
        void detectLocation();

    private:
        // Network operations
        void fetchWeatherDataAsync();
        WeatherData fetchWeatherDataSync(String const& location);

        // API implementations
        WeatherData fetchFromWttrIn(String const& location);
        WeatherData fetchFromOpenWeatherMap(String const& location, String const& apiKey = "");
        WeatherData fetchFromOpenMeteo(String const& location);

        // Data parsing
        WeatherData parseWttrInResponse(String const& jsonResponse);
        WeatherData parseOpenWeatherMapResponse(String const& jsonResponse);
        WeatherData parseOpenMeteoResponse(String const& jsonStr);
        WeatherCondition openMeteoWeatherCodeToCondition(int code);

        // HTTP utilities
        String makeHttpRequest(String const& url);
        String urlEncode(String const& value);

        // Geolocation utilities
        bool getLocationFromIP(double& latitude, double& longitude);
        bool geocodeLocation(String const& location, double& latitude, double& longitude);

        // Location utilities
        Location parseLocationFromResponse(String const& jsonResponse);
        String resolveLocationString(String const& location);

        // Condition mapping
        WeatherCondition mapWttrConditionCode(int code);
        WeatherCondition mapOpenWeatherConditionCode(int code);

        // Unit conversion helpers
        void convertWeatherDataUnits(WeatherData& data);

        // Error handling
        void notifyError(String const& message);
        void notifyDataUpdate(WeatherData const& data);
        void notifyLoadingStateChange(bool loading);
    };
}
