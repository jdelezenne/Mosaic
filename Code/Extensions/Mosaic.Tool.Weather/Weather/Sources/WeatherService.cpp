#include "WeatherService.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"

#include <chrono>
#include <iomanip>
#include <sstream>

#include <nlohmann/json.hpp>

#if defined(MOSAIC_PLATFORM_WINDOWS)
#include <winhttp.h>
#pragma comment(lib, "winhttp.lib")
#elif defined(MOSAIC_PLATFORM_MACOS) || defined(__linux__)
#include <curl/curl.h>
#endif

namespace Mosaic
{
    namespace
    {
        struct HttpResponse
        {
            String data;
            long statusCode = 0;
        };

#if defined(MOSAIC_PLATFORM_MACOS) || defined(__linux__)
        size_t WriteCallback(void* contents, size_t size, size_t count, HttpResponse* response)
        {
            size_t totalSize = size * count;
            response->data.append(static_cast<char*>(contents), totalSize);
            return totalSize;
        }
#endif
    }

    WeatherService::WeatherService()
    {
        lastUpdate = std::chrono::system_clock::now() - std::chrono::hours(24);
    }

    WeatherService::~WeatherService()
    {
        finalize();
    }

    bool WeatherService::initialize()
    {
        MOSAIC_LOG_DEBUG("Weather", "Initializing weather service");

        currentLocation = ExtensionSettings::get<String>("location");

        String tempUnitStr = ExtensionSettings::get<String>("temperatureUnit");
        if (tempUnitStr == "fahrenheit")
        {
            temperatureUnit = TemperatureUnit::Fahrenheit;
        }
        else if (tempUnitStr == "kelvin")
        {
            temperatureUnit = TemperatureUnit::Kelvin;
        }

        String windUnitStr = ExtensionSettings::get<String>("windSpeedUnit");
        if (windUnitStr == "mph")
        {
            windSpeedUnit = WindSpeedUnit::MilesPerHour;
        }
        else if (windUnitStr == "ms")
        {
            windSpeedUnit = WindSpeedUnit::MetersPerSecond;
        }

        String pressureUnitStr = ExtensionSettings::get<String>("pressureUnit");
        if (pressureUnitStr == "inHg")
        {
            pressureUnit = PressureUnit::InchesOfMercury;
        }
        else if (pressureUnitStr == "mmHg")
        {
            pressureUnit = PressureUnit::MillimetersOfMercury;
        }

        refreshIntervalMinutes = ExtensionSettings::get<int>("refreshInterval");

#if defined(MOSAIC_PLATFORM_MACOS) || defined(__linux__)
        curl_global_init(CURL_GLOBAL_DEFAULT);
#endif

        MOSAIC_LOG_INFO("Weather", "Weather service initialized");
        return true;
    }

    void WeatherService::finalize()
    {
        MOSAIC_LOG_DEBUG("Weather", "Finalizing weather service");

        shouldStop = true;
        if (fetchTask.valid())
        {
            fetchTask.wait();
        }

        // Clear all callbacks to prevent dangling pointers
        dataCallback = nullptr;
        loadingCallback = nullptr;
        errorCallback = nullptr;

#if defined(MOSAIC_PLATFORM_MACOS) || defined(__linux__)
        curl_global_cleanup();
#endif
    }

    void WeatherService::setLocation(String const& location)
    {
        if (currentLocation != location)
        {
            currentLocation = location;
            refreshWeatherData();
        }
    }

    void WeatherService::setTemperatureUnit(TemperatureUnit unit)
    {
        if (temperatureUnit != unit)
        {
            temperatureUnit = unit;
            if (currentData.isValid)
            {
                convertWeatherDataUnits(currentData);
                notifyDataUpdate(currentData);
            }
        }
    }

    void WeatherService::setWindSpeedUnit(WindSpeedUnit unit)
    {
        if (windSpeedUnit != unit)
        {
            windSpeedUnit = unit;
            if (currentData.isValid)
            {
                convertWeatherDataUnits(currentData);
                notifyDataUpdate(currentData);
            }
        }
    }

    void WeatherService::setPressureUnit(PressureUnit unit)
    {
        if (pressureUnit != unit)
        {
            pressureUnit = unit;
            if (currentData.isValid)
            {
                convertWeatherDataUnits(currentData);
                notifyDataUpdate(currentData);
            }
        }
    }

    void WeatherService::setRefreshInterval(int minutes)
    {
        refreshIntervalMinutes = std::max(1, minutes);
    }

    void WeatherService::refreshWeatherData()
    {
        if (isLoading)
        {
            return;
        }

        MOSAIC_LOG_DEBUG("Weather", "Starting weather data refresh for location: {}", currentLocation);

        fetchTask = std::async(
            std::launch::async,
            [this]()
            {
                fetchWeatherDataAsync();
            });
    }

    bool WeatherService::needsRefresh() const
    {
        auto const now = std::chrono::system_clock::now();
        auto const elapsed = std::chrono::duration_cast<std::chrono::minutes>(now - lastUpdate);
        return elapsed.count() >= refreshIntervalMinutes;
    }

    void WeatherService::setDataCallback(WeatherDataCallback callback)
    {
        dataCallback = callback;
    }

    void WeatherService::setLoadingCallback(WeatherLoadingCallback callback)
    {
        loadingCallback = callback;
    }

    void WeatherService::setErrorCallback(WeatherErrorCallback callback)
    {
        errorCallback = callback;
    }

    void WeatherService::detectLocation()
    {
        // For now, just use "auto" which will be handled by the weather service
        setLocation("auto");
    }

    void WeatherService::fetchWeatherDataAsync()
    {
        if (shouldStop)
        {
            return;
        }

        notifyLoadingStateChange(true);

        try
        {
            WeatherData newData = fetchWeatherDataSync(currentLocation);

            if (!shouldStop)
            {
                lastUpdate = std::chrono::system_clock::now();
                currentData = newData;
                convertWeatherDataUnits(currentData);
                notifyDataUpdate(currentData);
            }
        }
        catch (std::exception const& e)
        {
            if (!shouldStop)
            {
                MOSAIC_LOG_ERROR("Weather", "Failed to fetch weather data: {}", e.what());
                notifyError(e.what());
            }
        }

        if (!shouldStop)
        {
            notifyLoadingStateChange(false);
        }
    }

    WeatherData WeatherService::fetchWeatherDataSync(String const& location)
    {
        // Try Open-Meteo first for 10-day forecast (free, no API key required)
        try
        {
            return fetchFromOpenMeteo(location);
        }
        catch (std::exception const& e)
        {
            MOSAIC_LOG_WARNING("Weather", "Open-Meteo failed: {}", e.what());
        }

        // Fallback to wttr.in (only 3 days but more reliable current conditions)
        try
        {
            return fetchFromWttrIn(location);
        }
        catch (std::exception const& e)
        {
            MOSAIC_LOG_WARNING("Weather", "wttr.in failed: {}", e.what());
        }

        throw std::runtime_error("All weather APIs failed");
    }

    WeatherData WeatherService::fetchFromWttrIn(String const& location)
    {
        String locationParam = resolveLocationString(location);
        String url = "https://wttr.in/" + urlEncode(locationParam) + "?format=j1";

        MOSAIC_LOG_DEBUG("Weather", "Fetching from wttr.in: {}", url);

        String response = makeHttpRequest(url);
        if (response.isEmpty())
        {
            throw std::runtime_error("Empty response from wttr.in");
        }

        return parseWttrInResponse(response);
    }

    WeatherData WeatherService::parseWttrInResponse(String const& jsonResponse)
    {
        WeatherData data;

        try
        {
            auto json = nlohmann::json::parse(jsonResponse);

            // Parse location information
            if (json.contains("nearest_area") && json["nearest_area"].is_array() && !json["nearest_area"].empty())
            {
                auto const& area = json["nearest_area"][0];
                data.location.city = area.value("areaName", nlohmann::json::array()).empty() ? "Unknown" : area["areaName"][0].value("value", "Unknown");
                data.location.region = area.value("region", nlohmann::json::array()).empty() ? "" : area["region"][0].value("value", "");
                data.location.country = area.value("country", nlohmann::json::array()).empty() ? "Unknown" : area["country"][0].value("value", "Unknown");
                data.location.latitude = StringUtilities::tryParseDouble(area.value("latitude", "0.0")).getValueOr(0.0);
                data.location.longitude = StringUtilities::tryParseDouble(area.value("longitude", "0.0")).getValueOr(0.0);
            }

            // Parse current weather
            if (json.contains("current_condition") && json["current_condition"].is_array() && !json["current_condition"].empty())
            {
                auto const& current = json["current_condition"][0];

                data.current.temperature = StringUtilities::tryParseDouble(current.value("temp_C", "0")).getValueOr(0.0);
                data.current.feelsLike = StringUtilities::tryParseDouble(current.value("FeelsLikeC", "0")).getValueOr(0.0);
                data.current.humidity = StringUtilities::tryParseDouble(current.value("humidity", "0")).getValueOr(0.0);
                data.current.pressure = StringUtilities::tryParseDouble(current.value("pressure", "1013")).getValueOr(0.0);
                data.current.windSpeed = StringUtilities::tryParseDouble(current.value("windspeedKmph", "0")).getValueOr(0.0);
                data.current.windDirection = StringUtilities::tryParseDouble(current.value("winddirDegree", "0")).getValueOr(0.0);
                data.current.windDirectionText = current.value("winddir16Point", "N");
                data.current.visibility = StringUtilities::tryParseDouble(current.value("visibility", "10")).getValueOr(0.0);
                data.current.uvIndex = StringUtilities::tryParseDouble(current.value("uvIndex", "0")).getValueOr(0.0);
                data.current.cloudCover = StringUtilities::tryParseDouble(current.value("cloudcover", "0")).getValueOr(0.0);
                data.current.precipitation = StringUtilities::tryParseDouble(current.value("precipMM", "0")).getValueOr(0.0);

                // Parse condition
                if (current.contains("weatherDesc") && current["weatherDesc"].is_array() && !current["weatherDesc"].empty())
                {
                    data.current.conditionText = current["weatherDesc"][0].value("value", "Unknown");
                    data.current.condition = WeatherUtilities::stringToCondition(data.current.conditionText);
                    MOSAIC_LOG_DEBUG("Weather", "Parsed condition: '{}' -> {}", data.current.conditionText, static_cast<int>(data.current.condition));
                }

                data.current.weatherIcon = WeatherUtilities::getWeatherEmoji(data.current.condition);
                data.current.lastUpdated = std::chrono::system_clock::now();
            }

            // Parse hourly forecast
            if (json.contains("weather") && json["weather"].is_array())
            {
                for (auto const& day : json["weather"])
                {
                    if (day.contains("hourly") && day["hourly"].is_array())
                    {
                        String dateStr = day.value("date", "");
                        for (auto const& hour : day["hourly"])
                        {
                            HourlyWeather hourly;

                            // Parse time (hour is in format like "0", "300", "600", etc.)
                            auto baseDate = std::chrono::system_clock::now(); // Simplified - should parse dateStr
                            hourly.time = baseDate + std::chrono::hours(data.hourlyForecast.getCount());

                            hourly.temperature = StringUtilities::tryParseDouble(hour.value("tempC", "0")).getValueOr(0.0);
                            hourly.feelsLike = StringUtilities::tryParseDouble(hour.value("FeelsLikeC", "0")).getValueOr(0.0);
                            hourly.humidity = StringUtilities::tryParseDouble(hour.value("humidity", "0")).getValueOr(0.0);
                            hourly.windSpeed = StringUtilities::tryParseDouble(hour.value("windspeedKmph", "0")).getValueOr(0.0);
                            hourly.windDirection = StringUtilities::tryParseDouble(hour.value("winddirDegree", "0")).getValueOr(0.0);
                            hourly.precipitation = StringUtilities::tryParseDouble(hour.value("precipMM", "0")).getValueOr(0.0);
                            hourly.precipitationChance = StringUtilities::tryParseDouble(hour.value("chanceofrain", "0")).getValueOr(0.0);

                            if (hour.contains("weatherDesc") && hour["weatherDesc"].is_array() && !hour["weatherDesc"].empty())
                            {
                                hourly.conditionText = hour["weatherDesc"][0].value("value", "Unknown");
                                hourly.condition = WeatherUtilities::stringToCondition(hourly.conditionText);
                            }

                            hourly.weatherIcon = WeatherUtilities::getWeatherEmoji(hourly.condition);
                            data.hourlyForecast.append(hourly);

                            // Limit to next 24 hours
                            if (data.hourlyForecast.getCount() >= 24)
                            {
                                break;
                            }
                        }

                        if (data.hourlyForecast.getCount() >= 24)
                        {
                            break;
                        }
                    }
                }
            }

            // Parse daily forecast
            if (json.contains("weather") && json["weather"].is_array())
            {
                auto currentTime = std::chrono::system_clock::now();

                for (size_t i = 0; i < json["weather"].size() && i < 10; ++i)
                {
                    auto const& day = json["weather"][i];
                    DailyWeather daily;

                    daily.date = currentTime + std::chrono::hours(24 * i);
                    daily.maxTemperature = StringUtilities::tryParseDouble(day.value("maxtempC", "0")).getValueOr(0.0);
                    daily.minTemperature = StringUtilities::tryParseDouble(day.value("mintempC", "0")).getValueOr(0.0);
                    daily.avgTemperature = (daily.maxTemperature + daily.minTemperature) / 2.0;
                    daily.totalPrecipitation = StringUtilities::tryParseDouble(day.value("totalSnow_cm", "0")).getValueOr(0.0);
                    daily.uvIndex = StringUtilities::tryParseDouble(day.value("uvIndex", "0")).getValueOr(0.0);
                    daily.sunrise = day.value("astronomy", nlohmann::json::array()).empty() ? "06:00" : day["astronomy"][0].value("sunrise", "06:00");
                    daily.sunset = day.value("astronomy", nlohmann::json::array()).empty() ? "18:00" : day["astronomy"][0].value("sunset", "18:00");

                    // Use the middle hour for overall condition
                    if (day.contains("hourly") && day["hourly"].is_array() && day["hourly"].size() > 4)
                    {
                        auto const& midHour = day["hourly"][4]; // Around noon
                        if (midHour.contains("weatherDesc") && midHour["weatherDesc"].is_array() && !midHour["weatherDesc"].empty())
                        {
                            daily.conditionText = midHour["weatherDesc"][0].value("value", "Unknown");
                            daily.condition = WeatherUtilities::stringToCondition(daily.conditionText);
                        }
                    }

                    daily.weatherIcon = WeatherUtilities::getWeatherEmoji(daily.condition);
                    data.dailyForecast.append(daily);
                }
            }

            data.lastFetched = std::chrono::system_clock::now();
            data.isValid = true;
        }
        catch (std::exception const& e)
        {
            MOSAIC_LOG_ERROR("Weather", "Failed to parse wttr.in response: {}", e.what());
            data.isValid = false;
            data.errorMessage = "Failed to parse weather data: " + String(e.what());
        }

        return data;
    }

    WeatherData WeatherService::fetchFromOpenMeteo(String const& location)
    {
        // Open-Meteo provides 16-day forecast for free without API key
        String locationParam = resolveLocationString(location);

        double latitude, longitude;

        if (locationParam == "auto")
        {
            // Use IP-based geolocation for auto-detection
            if (!getLocationFromIP(latitude, longitude))
            {
                MOSAIC_LOG_WARNING("Weather", "Failed to get location from IP, falling back to wttr.in");
                return fetchFromWttrIn(locationParam);
            }
        }
        else
        {
            // Geocode the location name to coordinates
            if (!geocodeLocation(locationParam, latitude, longitude))
            {
                MOSAIC_LOG_WARNING("Weather", "Failed to geocode location '{}', falling back to wttr.in", locationParam);
                return fetchFromWttrIn(locationParam);
            }
        }

        String url = "https://api.open-meteo.com/v1/forecast?latitude=" + StringUtilities::toString(latitude) +
                     "&longitude=" + StringUtilities::toString(longitude) +
                     "&daily=weathercode,temperature_2m_max,temperature_2m_min&hourly=temperature_2m,relativehumidity_2m,weathercode,windspeed_10m&timezone=auto&forecast_days=10";

        MOSAIC_LOG_DEBUG("Weather", "Fetching from Open-Meteo for coordinates ({}, {}): {}", latitude, longitude, url);

        String response = makeHttpRequest(url);
        if (response.isEmpty())
        {
            throw std::runtime_error("Empty response from Open-Meteo");
        }

        return parseOpenMeteoResponse(response);
    }

    WeatherData WeatherService::parseOpenMeteoResponse(String const& jsonStr)
    {
        WeatherData data;
        data.isValid = false;

        try
        {
            nlohmann::json json = nlohmann::json::parse(jsonStr);

            // Current weather (use first hourly entry as current)
            if (json.contains("hourly") && json["hourly"].contains("temperature_2m"))
            {
                auto const& hourly = json["hourly"];
                if (!hourly["temperature_2m"].empty())
                {
                    data.current.temperature = hourly["temperature_2m"][0].get<double>();
                    data.current.humidity = hourly.contains("relativehumidity_2m") ? hourly["relativehumidity_2m"][0].get<double>() : 0.0;
                    data.current.windSpeed = hourly.contains("windspeed_10m") ? hourly["windspeed_10m"][0].get<double>() : 0.0;

                    if (hourly.contains("weathercode"))
                    {
                        int weatherCode = hourly["weathercode"][0].get<int>();
                        data.current.condition = openMeteoWeatherCodeToCondition(weatherCode);
                        data.current.conditionText = WeatherUtilities::conditionToString(data.current.condition);
                    }

                    data.current.feelsLike = data.current.temperature; // Approximate
                    data.current.lastUpdated = std::chrono::system_clock::now();
                }
            }

            // Daily forecast
            if (json.contains("daily"))
            {
                auto const& daily = json["daily"];
                auto currentTime = std::chrono::system_clock::now();

                size_t numDays = std::min(size_t(10), daily["temperature_2m_max"].size());
                for (size_t i = 0; i < numDays; ++i)
                {
                    DailyWeather dayWeather;
                    dayWeather.date = currentTime + std::chrono::hours(24 * i);
                    dayWeather.maxTemperature = daily["temperature_2m_max"][i].get<double>();
                    dayWeather.minTemperature = daily["temperature_2m_min"][i].get<double>();
                    // Note: DailyWeather struct doesn't include precipitation and windSpeed fields

                    if (daily.contains("weathercode"))
                    {
                        int weatherCode = daily["weathercode"][i].get<int>();
                        dayWeather.condition = openMeteoWeatherCodeToCondition(weatherCode);
                        dayWeather.conditionText = WeatherUtilities::conditionToString(dayWeather.condition);
                    }

                    data.dailyForecast.append(dayWeather);
                }
            }

            // Hourly forecast (next 24 hours)
            if (json.contains("hourly") && json["hourly"].contains("temperature_2m"))
            {
                auto const& hourly = json["hourly"];
                auto currentTime = std::chrono::system_clock::now();

                size_t numHours = std::min(size_t(24), hourly["temperature_2m"].size());
                for (size_t i = 1; i < numHours; ++i) // Skip first hour (current)
                {
                    HourlyWeather hourWeather;
                    hourWeather.time = currentTime + std::chrono::hours(i);
                    hourWeather.temperature = hourly["temperature_2m"][i].get<double>();
                    hourWeather.humidity = hourly.contains("relativehumidity_2m") ? hourly["relativehumidity_2m"][i].get<double>() : 0.0;
                    hourWeather.windSpeed = hourly.contains("windspeed_10m") ? hourly["windspeed_10m"][i].get<double>() : 0.0;

                    if (hourly.contains("weathercode"))
                    {
                        int weatherCode = hourly["weathercode"][i].get<int>();
                        hourWeather.condition = openMeteoWeatherCodeToCondition(weatherCode);
                        hourWeather.conditionText = WeatherUtilities::conditionToString(hourWeather.condition);
                    }

                    hourWeather.feelsLike = hourWeather.temperature; // Approximate
                    data.hourlyForecast.append(hourWeather);
                }
            }

            data.location.city = "Current Location"; // Open-Meteo doesn't return location name
            data.lastFetched = std::chrono::system_clock::now();
            data.isValid = true;

            MOSAIC_LOG_INFO("Weather", "Successfully parsed Open-Meteo weather data with {} daily forecasts", data.dailyForecast.getCount());
        }
        catch (std::exception const& e)
        {
            MOSAIC_LOG_ERROR("Weather", "Failed to parse Open-Meteo response: {}", e.what());
            data.isValid = false;
            data.errorMessage = "Failed to parse weather data: " + String(e.what());
        }

        return data;
    }

    WeatherCondition WeatherService::openMeteoWeatherCodeToCondition(int code)
    {
        // Convert Open-Meteo weather codes to our conditions
        // Reference: https://open-meteo.com/en/docs
        switch (code)
        {
            case 0:
                return WeatherCondition::Clear;
            case 1:
            case 2:
            case 3:
                return WeatherCondition::PartlyCloudy;
            case 45:
            case 48:
                return WeatherCondition::Fog;
            case 51:
            case 53:
            case 55:
                return WeatherCondition::LightRain;
            case 61:
            case 63:
            case 65:
                return WeatherCondition::ModerateRain;
            case 66:
            case 67:
                return WeatherCondition::HeavyRain;
            case 71:
            case 73:
            case 75:
                return WeatherCondition::LightSnow;
            case 77:
                return WeatherCondition::ModerateSnow;
            case 80:
            case 81:
            case 82:
                return WeatherCondition::RainShowers;
            case 85:
            case 86:
                return WeatherCondition::HeavySnow;
            case 95:
            case 96:
            case 99:
                return WeatherCondition::Thunderstorm;
            default:
                return WeatherCondition::Unknown;
        }
    }

    String WeatherService::makeHttpRequest(String const& url)
    {
#if defined(MOSAIC_PLATFORM_MACOS) || defined(__linux__)
        CURL* curl = curl_easy_init();
        if (!curl)
        {
            throw std::runtime_error("Failed to initialize CURL");
        }

        HttpResponse response;

        curl_easy_setopt(curl, CURLOPT_URL, url.asPointer());
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 30L);
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
        curl_easy_setopt(curl, CURLOPT_USERAGENT, "Mosaic Weather Extension/1.0");

        CURLcode res = curl_easy_perform(curl);
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &response.statusCode);
        curl_easy_cleanup(curl);

        if (res != CURLE_OK)
        {
            throw std::runtime_error(std::string((String("CURL request failed: ") + String(curl_easy_strerror(res)))));
        }

        if (response.statusCode != 200)
        {
            throw std::runtime_error(std::string((String("HTTP request failed with status: ") + StringUtilities::toString(response.statusCode))));
        }

        return response.data;
#else
        // Windows implementation would go here using WinHTTP
        throw std::runtime_error("HTTP requests not implemented for this platform");
#endif
    }

    String WeatherService::urlEncode(String const& value)
    {
        std::ostringstream escaped;
        escaped.fill('0');
        escaped << std::hex;

        for (char c : value)
        {
            if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~')
            {
                escaped << c;
            }
            else
            {
                escaped << std::uppercase;
                escaped << '%' << std::setw(2) << static_cast<int>(static_cast<unsigned char>(c));
                escaped << std::nouppercase;
            }
        }

        return escaped.str();
    }

    bool WeatherService::getLocationFromIP(double& latitude, double& longitude)
    {
        try
        {
            // Use ipapi.co for free IP geolocation
            String url = "http://ipapi.co/json/";
            String response = makeHttpRequest(url);

            if (response.isEmpty())
            {
                return false;
            }

            nlohmann::json json = nlohmann::json::parse(response);

            if (json.contains("latitude") && json.contains("longitude"))
            {
                latitude = json["latitude"].get<double>();
                longitude = json["longitude"].get<double>();

                MOSAIC_LOG_INFO("Weather", "Got location from IP: ({}, {})", latitude, longitude);
                return true;
            }
        }
        catch (std::exception const& e)
        {
            MOSAIC_LOG_ERROR("Weather", "Failed to get location from IP: {}", e.what());
        }

        return false;
    }

    bool WeatherService::geocodeLocation(String const& location, double& latitude, double& longitude)
    {
        try
        {
            // Use Open-Meteo's geocoding API (free)
            String url = "https://geocoding-api.open-meteo.com/v1/search?name=" + urlEncode(location) + "&count=1";
            String response = makeHttpRequest(url);

            if (response.isEmpty())
            {
                return false;
            }

            nlohmann::json json = nlohmann::json::parse(response);

            if (json.contains("results") && json["results"].is_array() && !json["results"].empty())
            {
                auto const& result = json["results"][0];
                if (result.contains("latitude") && result.contains("longitude"))
                {
                    latitude = result["latitude"].get<double>();
                    longitude = result["longitude"].get<double>();

                    MOSAIC_LOG_INFO("Weather", "Geocoded '{}' to ({}, {})", location, latitude, longitude);
                    return true;
                }
            }
        }
        catch (std::exception const& e)
        {
            MOSAIC_LOG_ERROR("Weather", "Failed to geocode location '{}': {}", location, e.what());
        }

        return false;
    }

    String WeatherService::resolveLocationString(String const& location)
    {
        if (location == "auto" || location.isEmpty())
        {
            return "auto";
        }
        return location;
    }

    void WeatherService::convertWeatherDataUnits(WeatherData& data)
    {
        // Convert temperatures
        if (temperatureUnit != TemperatureUnit::Celsius)
        {
            data.current.temperature = WeatherUtilities::convertTemperature(
                data.current.temperature, TemperatureUnit::Celsius, temperatureUnit);
            data.current.feelsLike = WeatherUtilities::convertTemperature(
                data.current.feelsLike, TemperatureUnit::Celsius, temperatureUnit);

            for (auto& hourly : data.hourlyForecast)
            {
                hourly.temperature = WeatherUtilities::convertTemperature(
                    hourly.temperature, TemperatureUnit::Celsius, temperatureUnit);
                hourly.feelsLike = WeatherUtilities::convertTemperature(
                    hourly.feelsLike, TemperatureUnit::Celsius, temperatureUnit);
            }

            for (auto& daily : data.dailyForecast)
            {
                daily.maxTemperature = WeatherUtilities::convertTemperature(
                    daily.maxTemperature, TemperatureUnit::Celsius, temperatureUnit);
                daily.minTemperature = WeatherUtilities::convertTemperature(
                    daily.minTemperature, TemperatureUnit::Celsius, temperatureUnit);
                daily.avgTemperature = WeatherUtilities::convertTemperature(
                    daily.avgTemperature, TemperatureUnit::Celsius, temperatureUnit);
            }
        }

        // Convert wind speeds and pressures would be implemented similarly
    }

    void WeatherService::notifyError(String const& message)
    {
        if (errorCallback)
        {
            errorCallback(message);
        }
    }

    void WeatherService::notifyDataUpdate(WeatherData const& data)
    {
        if (dataCallback)
        {
            dataCallback(data);
        }
    }

    void WeatherService::notifyLoadingStateChange(bool loading)
    {
        isLoading = loading;
        if (loadingCallback)
        {
            loadingCallback(loading);
        }
    }
}
