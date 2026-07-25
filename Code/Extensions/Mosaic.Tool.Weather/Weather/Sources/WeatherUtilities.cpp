#include "Mosaic/Core/StringUtilities.hpp"
#include "WeatherData.hpp"

#include <iomanip>
#include <sstream>

namespace Mosaic
{
    String WeatherUtilities::conditionToString(WeatherCondition condition)
    {
        switch (condition)
        {
            case WeatherCondition::Clear:
                return "Clear";

            case WeatherCondition::PartlyCloudy:
                return "Partly Cloudy";

            case WeatherCondition::Cloudy:
                return "Cloudy";

            case WeatherCondition::Overcast:
                return "Overcast";

            case WeatherCondition::Mist:
                return "Mist";

            case WeatherCondition::Fog:
                return "Fog";

            case WeatherCondition::LightRain:
                return "Light Rain";

            case WeatherCondition::ModerateRain:
                return "Moderate Rain";

            case WeatherCondition::HeavyRain:
                return "Heavy Rain";

            case WeatherCondition::LightSnow:
                return "Light Snow";

            case WeatherCondition::ModerateSnow:
                return "Moderate Snow";

            case WeatherCondition::RainShowers:
                return "Rain Showers";

            case WeatherCondition::HeavySnow:
                return "Heavy Snow";

            case WeatherCondition::Thunderstorm:
                return "Thunderstorm";

            case WeatherCondition::Unknown:
            default:
                return "Unknown";
        }
    }

    WeatherCondition WeatherUtilities::stringToCondition(String const& conditionText)
    {
        String lower = StringUtilities::toLower(conditionText);

        if (lower.findFirst("clear") != String::InvalidIndex || lower.findFirst("sunny") != String::InvalidIndex)
        {
            return WeatherCondition::Clear;
        }
        else if (lower.findFirst("partly") != String::InvalidIndex || lower.findFirst("scattered") != String::InvalidIndex)
        {
            return WeatherCondition::PartlyCloudy;
        }
        else if (lower.findFirst("cloudy") != String::InvalidIndex)
        {
            return WeatherCondition::Cloudy;
        }
        else if (lower.findFirst("overcast") != String::InvalidIndex)
        {
            return WeatherCondition::Overcast;
        }
        else if (lower.findFirst("mist") != String::InvalidIndex)
        {
            return WeatherCondition::Mist;
        }
        else if (lower.findFirst("fog") != String::InvalidIndex)
        {
            return WeatherCondition::Fog;
        }
        else if (lower.findFirst("thunder") != String::InvalidIndex || lower.findFirst("storm") != String::InvalidIndex)
        {
            return WeatherCondition::Thunderstorm;
        }
        else if (lower.findFirst("snow") != String::InvalidIndex)
        {
            if (lower.findFirst("light") != String::InvalidIndex)
            {
                return WeatherCondition::LightSnow;
            }
            else if (lower.findFirst("heavy") != String::InvalidIndex)
            {
                return WeatherCondition::HeavySnow;
            }

            return WeatherCondition::ModerateSnow;
        }
        else if (lower.findFirst("rain") != String::InvalidIndex || lower.findFirst("shower") != String::InvalidIndex)
        {
            if (lower.findFirst("light") != String::InvalidIndex)
            {
                return WeatherCondition::LightRain;
            }
            else if (lower.findFirst("heavy") != String::InvalidIndex)
            {
                return WeatherCondition::HeavyRain;
            }

            return WeatherCondition::ModerateRain;
        }

        return WeatherCondition::Unknown;
    }

    String WeatherUtilities::getWeatherEmoji(WeatherCondition condition)
    {
        switch (condition)
        {
            case WeatherCondition::Clear:
                return "☀️";

            case WeatherCondition::PartlyCloudy:
                return "⛅";

            case WeatherCondition::Cloudy:
                return "☁️";

            case WeatherCondition::Overcast:
                return "☁️";

            case WeatherCondition::Mist:
            case WeatherCondition::Fog:
                return "🌫️";

            case WeatherCondition::LightRain:
                return "🌦️";

            case WeatherCondition::ModerateRain:
                return "🌧️";

            case WeatherCondition::HeavyRain:
                return "⛈️";

            case WeatherCondition::LightSnow:
                return "🌨️";

            case WeatherCondition::RainShowers:
                return "☔️";

            case WeatherCondition::ModerateSnow:
            case WeatherCondition::HeavySnow:
                return "❄️";

            case WeatherCondition::Thunderstorm:
                return "⛈️";

            case WeatherCondition::Unknown:
            default:
                return "❓";
        }
    }

    double WeatherUtilities::convertTemperature(double temperature, TemperatureUnit from, TemperatureUnit to)
    {
        if (from == to)
        {
            return temperature;
        }

        // First convert to Celsius
        double celsius = temperature;
        if (from == TemperatureUnit::Fahrenheit)
        {
            celsius = (temperature - 32.0) * 5.0 / 9.0;
        }
        else if (from == TemperatureUnit::Kelvin)
        {
            celsius = temperature - 273.15;
        }

        // Then convert from Celsius to target unit
        switch (to)
        {
            case TemperatureUnit::Celsius:
                return celsius;

            case TemperatureUnit::Fahrenheit:
                return (celsius * 9.0 / 5.0) + 32.0;

            case TemperatureUnit::Kelvin:
                return celsius + 273.15;

            default:
                return celsius;
        }
    }

    String WeatherUtilities::formatTemperature(double temperature, TemperatureUnit unit)
    {
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(1) << temperature;

        switch (unit)
        {
            case TemperatureUnit::Celsius:
                oss << "°C";
                break;

            case TemperatureUnit::Fahrenheit:
                oss << "°F";
                break;

            case TemperatureUnit::Kelvin:
                oss << "K";
                break;
        }

        return oss.str();
    }

    double WeatherUtilities::convertWindSpeed(double windSpeed, WindSpeedUnit from, WindSpeedUnit to)
    {
        if (from == to)
        {
            return windSpeed;
        }

        // First convert to m/s
        double ms = windSpeed;
        if (from == WindSpeedUnit::KilometersPerHour)
        {
            ms = windSpeed / 3.6;
        }
        else if (from == WindSpeedUnit::MilesPerHour)
        {
            ms = windSpeed * 0.44704;
        }

        // Then convert from m/s to target unit
        switch (to)
        {
            case WindSpeedUnit::MetersPerSecond:
                return ms;

            case WindSpeedUnit::KilometersPerHour:
                return ms * 3.6;

            case WindSpeedUnit::MilesPerHour:
                return ms / 0.44704;

            default:
                return ms;
        }
    }

    String WeatherUtilities::formatWindSpeed(double windSpeed, WindSpeedUnit unit)
    {
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(1) << windSpeed;

        switch (unit)
        {
            case WindSpeedUnit::KilometersPerHour:
                oss << " km/h";
                break;

            case WindSpeedUnit::MilesPerHour:
                oss << " mph";
                break;

            case WindSpeedUnit::MetersPerSecond:
                oss << " m/s";
                break;
        }

        return oss.str();
    }

    double WeatherUtilities::convertPressure(double pressure, PressureUnit from, PressureUnit to)
    {
        if (from == to)
        {
            return pressure;
        }

        // First convert to hPa
        double hPa = pressure;
        if (from == PressureUnit::InchesOfMercury)
        {
            hPa = pressure * 33.8639;
        }
        else if (from == PressureUnit::MillimetersOfMercury)
        {
            hPa = pressure * 1.33322;
        }

        // Then convert from hPa to target unit
        switch (to)
        {
            case PressureUnit::Hectopascals:
                return hPa;

            case PressureUnit::InchesOfMercury:
                return hPa / 33.8639;

            case PressureUnit::MillimetersOfMercury:
                return hPa / 1.33322;

            default:
                return hPa;
        }
    }

    String WeatherUtilities::formatPressure(double pressure, PressureUnit unit)
    {
        std::ostringstream oss;

        switch (unit)
        {
            case PressureUnit::Hectopascals:
                oss << std::fixed << std::setprecision(1) << pressure << " hPa";
                break;

            case PressureUnit::InchesOfMercury:
                oss << std::fixed << std::setprecision(2) << pressure << " inHg";
                break;

            case PressureUnit::MillimetersOfMercury:
                oss << std::fixed << std::setprecision(1) << pressure << " mmHg";
                break;
        }

        return oss.str();
    }

    String WeatherUtilities::formatWindDirection(double degrees)
    {
        const Vector<String> directions = {
            "N", "NNE", "NE", "ENE", "E", "ESE", "SE", "SSE", "S", "SSW", "SW", "WSW", "W", "WNW", "NW", "NNW"};

        int index = static_cast<int>((degrees + 11.25) / 22.5) % 16;
        return directions[index];
    }

    String WeatherUtilities::formatTime(std::chrono::system_clock::time_point const& time, String const& format)
    {
        auto timeT = std::chrono::system_clock::to_time_t(time);
        auto tm = *std::localtime(&timeT);

        std::ostringstream oss;
        oss << std::put_time(&tm, format.asPointer());
        return oss.str();
    }

    String WeatherUtilities::formatDate(std::chrono::system_clock::time_point const& date, String const& format)
    {
        return formatTime(date, format);
    }

    String WeatherUtilities::formatHumidity(double humidity)
    {
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(0) << humidity << "%";
        return oss.str();
    }

    String WeatherUtilities::formatVisibility(double visibility)
    {
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(1) << visibility << " km";
        return oss.str();
    }

    String WeatherUtilities::formatUVIndex(double uvIndex)
    {
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(1) << uvIndex;
        return oss.str();
    }

    String WeatherUtilities::getUVIndexDescription(double uvIndex)
    {
        if (uvIndex <= 2.0)
        {
            return "Low";
        }
        else if (uvIndex <= 5.0)
        {
            return "Moderate";
        }
        else if (uvIndex <= 7.0)
        {
            return "High";
        }
        else if (uvIndex <= 10.0)
        {
            return "Very High";
        }
        else
        {
            return "Extreme";
        }
    }

}
