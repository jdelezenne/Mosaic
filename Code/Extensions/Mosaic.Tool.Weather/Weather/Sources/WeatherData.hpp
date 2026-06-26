#pragma once

#include "Mosaic/Core/Common.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"

#include <chrono>
#include <functional>

namespace Mosaic
{
    enum class WeatherCondition
    {
        Clear,
        PartlyCloudy,
        Cloudy,
        Overcast,
        Mist,
        Fog,
        LightRain,
        ModerateRain,
        HeavyRain,
        LightSnow,
        ModerateSnow,
        RainShowers,
        HeavySnow,
        Thunderstorm,
        Unknown
    };

    enum class TemperatureUnit
    {
        Celsius,
        Fahrenheit,
        Kelvin
    };

    enum class WindSpeedUnit
    {
        KilometersPerHour,
        MilesPerHour,
        MetersPerSecond
    };

    enum class PressureUnit
    {
        Hectopascals,
        InchesOfMercury,
        MillimetersOfMercury
    };

    struct Location
    {
        String city;
        String region;
        String country;
        double latitude = 0.0;
        double longitude = 0.0;
        String timeZone;
    };

    struct CurrentWeather
    {
        WeatherCondition condition = WeatherCondition::Unknown;
        String conditionText;
        double temperature = 0.0;
        double feelsLike = 0.0;
        double humidity = 0.0;
        double pressure = 0.0;
        double windSpeed = 0.0;
        double windDirection = 0.0;
        String windDirectionText;
        double visibility = 0.0;
        double uvIndex = 0.0;
        double cloudCover = 0.0;
        double precipitation = 0.0;
        std::chrono::system_clock::time_point lastUpdated;
        String weatherIcon;
    };

    struct HourlyWeather
    {
        std::chrono::system_clock::time_point time;
        WeatherCondition condition = WeatherCondition::Unknown;
        String conditionText;
        double temperature = 0.0;
        double feelsLike = 0.0;
        double humidity = 0.0;
        double windSpeed = 0.0;
        double windDirection = 0.0;
        double precipitation = 0.0;
        double precipitationChance = 0.0;
        String weatherIcon;
    };

    struct DailyWeather
    {
        std::chrono::system_clock::time_point date;
        WeatherCondition condition = WeatherCondition::Unknown;
        String conditionText;
        double maxTemperature = 0.0;
        double minTemperature = 0.0;
        double avgTemperature = 0.0;
        double maxWindSpeed = 0.0;
        double totalPrecipitation = 0.0;
        double avgHumidity = 0.0;
        double avgVisibility = 0.0;
        double uvIndex = 0.0;
        String sunrise;
        String sunset;
        String moonPhase;
        String weatherIcon;
    };

    struct WeatherAlert
    {
        String headline;
        String description;
        String severity;
        String urgency;
        String certainty;
        std::chrono::system_clock::time_point effective;
        std::chrono::system_clock::time_point expires;
        Vector<String> areas;
    };

    struct WeatherData
    {
        Location location;
        CurrentWeather current;
        Vector<HourlyWeather> hourlyForecast;
        Vector<DailyWeather> dailyForecast;
        Vector<WeatherAlert> alerts;
        std::chrono::system_clock::time_point lastFetched;
        bool isValid = false;
        String errorMessage;
    };

    /// @brief Callback function for weather data updates
    using WeatherDataCallback = std::function<void(WeatherData const& data)>;

    /// @brief Callback function for weather loading state changes
    using WeatherLoadingCallback = std::function<void(bool isLoading)>;

    /// @brief Callback function for weather errors
    using WeatherErrorCallback = std::function<void(String const& error)>;

    class WeatherUtilities final
    {
        MOSAIC_STATIC_CLASS(WeatherUtilities);

    public:
        static String conditionToString(WeatherCondition condition);
        static WeatherCondition stringToCondition(String const& conditionText);
        static String getWeatherEmoji(WeatherCondition condition);

        static double convertTemperature(double temperature, TemperatureUnit from, TemperatureUnit to);
        static String formatTemperature(double temperature, TemperatureUnit unit);

        static double convertWindSpeed(double windSpeed, WindSpeedUnit from, WindSpeedUnit to);
        static String formatWindSpeed(double windSpeed, WindSpeedUnit unit);

        static double convertPressure(double pressure, PressureUnit from, PressureUnit to);
        static String formatPressure(double pressure, PressureUnit unit);

        static String formatWindDirection(double degrees);
        static String formatTime(std::chrono::system_clock::time_point const& time, String const& format = "%H:%M");
        static String formatDate(std::chrono::system_clock::time_point const& date, String const& format = "%Y-%m-%d");

        static String formatHumidity(double humidity);
        static String formatVisibility(double visibility);
        static String formatUVIndex(double uvIndex);
        static String getUVIndexDescription(double uvIndex);
    };
}
