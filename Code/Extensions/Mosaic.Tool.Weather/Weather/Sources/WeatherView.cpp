#include "WeatherView.hpp"

#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/MathUtilities.hpp"
#include "Mosaic/Extensions/ExtensionService.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/Utilities.hpp"

namespace Mosaic
{
    namespace
    {
        // Color utility functions
        ImVec4 getConditionColor(WeatherCondition condition)
        {
            switch (condition)
            {
                case WeatherCondition::Clear:
                    return ImVec4(1.0f, 0.8f, 0.0f, 1.0f); // Bright yellow

                case WeatherCondition::PartlyCloudy:
                    return ImVec4(0.7f, 0.8f, 1.0f, 1.0f); // Light blue

                case WeatherCondition::Cloudy:
                case WeatherCondition::Overcast:
                    return ImVec4(0.6f, 0.6f, 0.6f, 1.0f); // Gray

                case WeatherCondition::Mist:
                case WeatherCondition::Fog:
                    return ImVec4(0.8f, 0.8f, 0.8f, 1.0f); // Light gray

                case WeatherCondition::LightRain:
                case WeatherCondition::ModerateRain:
                case WeatherCondition::HeavyRain:
                    return ImVec4(0.3f, 0.5f, 0.8f, 1.0f); // Blue

                case WeatherCondition::RainShowers:
                    return ImVec4(0.7f, 0.7f, 0.8f, 1.0f); // Light blue-white

                case WeatherCondition::LightSnow:
                case WeatherCondition::ModerateSnow:
                case WeatherCondition::HeavySnow:
                    return ImVec4(0.9f, 0.9f, 1.0f, 1.0f); // Light blue-white

                case WeatherCondition::Thunderstorm:
                    return ImVec4(0.4f, 0.2f, 0.6f, 1.0f); // Dark purple

                case WeatherCondition::Unknown:
                default:
                    return ImVec4(0.5f, 0.5f, 0.5f, 1.0f); // Medium gray
            }
        }

        ImVec4 getTemperatureColor(double temperature, TemperatureUnit unit)
        {
            // Convert to Celsius for consistent color mapping
            double celsius = WeatherUtilities::convertTemperature(temperature, unit, TemperatureUnit::Celsius);

            if (celsius <= 0.0)
            {
                return ImVec4(0.3f, 0.7f, 1.0f, 1.0f); // Cold blue
            }
            else if (celsius <= 10.0)
            {
                return ImVec4(0.5f, 0.8f, 1.0f, 1.0f); // Cool blue
            }
            else if (celsius <= 20.0)
            {
                return ImVec4(0.2f, 0.8f, 0.2f, 1.0f); // Mild green
            }
            else if (celsius <= 30.0)
            {
                return ImVec4(1.0f, 0.8f, 0.2f, 1.0f); // Warm yellow
            }
            else if (celsius <= 40.0)
            {
                return ImVec4(1.0f, 0.5f, 0.2f, 1.0f); // Hot orange
            }
            else
            {
                return ImVec4(1.0f, 0.2f, 0.2f, 1.0f); // Extreme red
            }
        }
    }
    WeatherView::WeatherView()
        : ToolView(UI::ViewLayoutFlags::None), weatherService(std::make_unique<WeatherService>())
        , lastAnimationUpdate(std::chrono::system_clock::now())
    {
    }

    WeatherView::~WeatherView()
    {
        MOSAIC_LOG_DEBUG("Weather", "Destroying weather view");

        if (weatherService)
        {
            weatherService->finalize();
        }

        MOSAIC_LOG_DEBUG("Weather", "Weather view destroyed");
    }

    bool WeatherView::initialize()
    {
        MOSAIC_LOG_DEBUG("Weather", "Initializing weather view");

        // Initialize ImageCache with SystemService
        if (auto* systemService = MOSAIC_SERVICE(SystemService))
        {
            imageCache = std::make_unique<ImageCache>(systemService);
        }
        else
        {
            MOSAIC_LOG_WARNING("Weather", "SystemService not available, ImageCache not initialized");
        }

        if (!weatherService->initialize())
        {
            MOSAIC_LOG_ERROR("Weather", "Failed to initialize weather service");
            return false;
        }

        // Initialize weather icon paths
        initializeWeatherIcons();

        // Preload weather icons for better performance
        preloadWeatherIcons();

        // Set up callbacks
        weatherService->setDataCallback([this](WeatherData const& data)
                                        {
                                            onWeatherDataUpdated(data);
                                        });

        weatherService->setLoadingCallback([this](bool isLoading)
                                           {
                                               onWeatherLoadingChanged(isLoading);
                                           });

        weatherService->setErrorCallback([this](String const& error)
                                         {
                                             onWeatherError(error);
                                         });

        loadSettings();

        // Start with initial data fetch
        weatherService->refreshWeatherData();

        MOSAIC_LOG_INFO("Weather", "Weather view initialized successfully");
        return true;
    }

    void WeatherView::finalize()
    {
        if (weatherService)
        {
            weatherService->finalize();
            weatherService.reset();
        }
    }

    void WeatherView::renderContent()
    {
        if (weatherService == nullptr)
        {
            return;
        }

        updateAnimations();

        // Compact padding and spacing
        ImGui::pushStyleVar(ImGui::StyleVar::WindowPadding, ImVec2(8.0f, 8.0f));
        ImGui::pushStyleVar(ImGui::StyleVar::ItemSpacing, ImVec2(4.0f, 4.0f));

        // Fixed header with location, refresh, and view menu - always visible
        renderLocationHeader();

        // Calculate remaining space for scrollable content
        ImVec2 const availableRegion = ImGui::getContentSize();

        // Scrollable content area - use full available height
        if (ImGui::beginChild("WeatherScrollableContent", ImVec2(0, availableRegion.y), ImGui::ChildFlags::None, ImGui::WindowFlags::AlwaysVerticalScrollbar))
        {
            // Ultra-compact spacing for content to fit more on screen
            ImGui::pushStyleVar(ImGui::StyleVar::ItemSpacing, ImVec2(4.0f, 2.0f));

            // Current weather section (always visible if data available)
            if (showCurrentConditions)
            {
                renderCurrentWeather();
            }

            // Weather details
            if (showWeatherDetails)
            {
                ImGui::separator();
                renderWeatherDetails();
            }

            // Forecasts (only show if selected)
            if (showHourlyForecast)
            {
                ImGui::separator();
                renderHourlyForecast();
            }

            if (showDailyForecast)
            {
                ImGui::separator();
                renderDailyForecast();
            }

            // Weather alerts (only if data available and visible)
            WeatherData const& data = weatherService->getCurrentData();
            if (showWeatherAlerts && !data.alerts.isEmpty())
            {
                ImGui::separator();
                renderWeatherAlerts();
            }

            ImGui::popStyleVar(); // ItemSpacing for content
        }
        ImGui::endChild();

        ImGui::popStyleVar(2);
    }

    void WeatherView::renderLocationHeader()
    {
        WeatherData const& data = weatherService->getCurrentData();

        // Location name
        if (data.isValid)
        {
            UI::ScopedFont boldFont(UI::getBoldFont());
            ImGui::text(data.location.city);

            if (!data.location.region.isEmpty())
            {
                ImGui::sameLine();
                ImGui::textDisabledFormat(", {}", data.location.region);
            }
        }
        else
        {
            ImGui::text("Weather");
        }

        // Right-aligned controls
        ImGui::sameLine();
        float const buttonWidth = 24.0f;
        ImGui::SetCursorPosX(ImGui::GetContentRegionMax().x - (buttonWidth * 3 + 16.0f));

        // View menu button
        if (ImGui::button("👁️", ImVec2(buttonWidth, 0)))
        {
            ImGui::openPopup("ViewOptionsPopup");
        }
        ImGui::sameLine();

        // Location button
        if (ImGui::button("📍", ImVec2(buttonWidth, 0)))
        {
            showLocationInput = !showLocationInput;
        }
        ImGui::sameLine();

        // Refresh button
        bool const isLoading = weatherService->getIsLoading();
        if (isLoading)
        {
            ImGui::pushStyleColor(ImGui::Color::Button, ImVec4(0.3f, 0.6f, 1.0f, 0.5f));
        }

        if (ImGui::button("🔄", ImVec2(buttonWidth, 0)) && !isLoading)
        {
            weatherService->refreshWeatherData();
        }

        if (isLoading)
        {
            ImGui::popStyleColor();
        }

        // View options popup
        if (ImGui::beginPopup("ViewOptionsPopup"))
        {
            ImGui::text("Show Sections:");
            ImGui::separator();

            if (ImGui::menuItem("Current Weather", nullptr, &showCurrentConditions))
            {
                saveSettings();
            }

            if (ImGui::menuItem("Weather Details", nullptr, &showWeatherDetails))
            {
                saveSettings();
            }

            if (ImGui::menuItem("Hourly Forecast", nullptr, &showHourlyForecast))
            {
                saveSettings();
            }

            if (ImGui::menuItem("Daily Forecast", nullptr, &showDailyForecast))
            {
                saveSettings();
            }

            WeatherData const& data = weatherService->getCurrentData();
            if (!data.alerts.isEmpty())
            {
                if (ImGui::menuItem("Weather Alerts", nullptr, &showWeatherAlerts))
                {
                    saveSettings();
                }
            }

            ImGui::endPopup();
        }

        // Location input popup
        if (showLocationInput)
        {
            renderLocationInput();
        }

        // Last update time
        if (data.isValid)
        {
            ImGui::textDisabledFormat("Updated: {}", formatUpdateTime());
        }
    }

    void WeatherView::renderCurrentWeather()
    {
        WeatherData const& data = weatherService->getCurrentData();

        if (!data.isValid)
        {
            ImGui::text("Loading weather data...");
            return;
        }

        CurrentWeather const& current = data.current;

        // Compact weather icon and temperature
        ImVec2 const iconSize(60.0f, 60.0f);
        renderWeatherIcon(current.condition, iconSize);

        ImGui::sameLine();

        // Temperature display
        ImVec2 const tempSize(100.0f, 60.0f);
        renderTemperatureDisplay(current.temperature, weatherService->getTemperatureUnit(), tempSize);

        ImGui::sameLine();

        // Condition text and feels like
        ImGui::beginGroup();
        {
            UI::ScopedFont boldFont(UI::getBoldFont());
            ImGui::text(current.conditionText);
        }

        if (showFeelsLike)
        {
            String feelsLikeText = "Feels like " +
                                   WeatherUtilities::formatTemperature(current.feelsLike, weatherService->getTemperatureUnit());
            ImGui::textDisabled(feelsLikeText);
        }

        ImGui::textFormat("Updated: {}", WeatherUtilities::formatTime(current.lastUpdated, "%H:%M"));
        ImGui::endGroup();
    }

    void WeatherView::renderWeatherDetails()
    {
        WeatherData const& data = weatherService->getCurrentData();
        if (!data.isValid)
        {
            return;
        }

        CurrentWeather const& current = data.current;

        ImGui::spacing();

        // Create a compact grid layout for weather details with fixed column widths
        float const columnWidth = 120.0f; // Fixed width for each column
        float const spacing = 20.0f;      // Space between columns

        // Left column with fixed height and width
        ImGui::beginChild("WeatherDetailsLeft", ImVec2(columnWidth, 100.0f), ImGui::ChildFlags::None, ImGui::WindowFlags::NoScrollbar);

        if (showWindInfo)
        {
            ImGui::text("💨 Wind");
            ImGui::sameLine();
            String windText = WeatherUtilities::formatWindSpeed(current.windSpeed, weatherService->getWindSpeedUnit()) +
                              " " + WeatherUtilities::formatWindDirection(current.windDirection);
            ImGui::textColored(ImVec4(0.7f, 0.9f, 1.0f, 1.0f), windText);
        }

        if (showHumidity)
        {
            ImGui::text("💧 Humidity");
            ImGui::sameLine();
            ImGui::textColored(ImVec4(0.7f, 0.9f, 1.0f, 1.0f), WeatherUtilities::formatHumidity(current.humidity));
        }

        if (showPressure)
        {
            ImGui::text("🌡️ Pressure");
            ImGui::sameLine();
            ImGui::textColored(ImVec4(0.7f, 0.9f, 1.0f, 1.0f), WeatherUtilities::formatPressure(current.pressure, weatherService->getPressureUnit()));
        }

        ImGui::endChild();

        ImGui::sameLine(0.0f, spacing); // Controlled spacing between columns

        // Right column with fixed height and width
        ImGui::beginChild("WeatherDetailsRight", ImVec2(columnWidth, 100.0f), ImGui::ChildFlags::None, ImGui::WindowFlags::NoScrollbar);

        if (showVisibility)
        {
            ImGui::text("👁️ Visibility");
            ImGui::sameLine();
            ImGui::textColored(ImVec4(0.7f, 0.9f, 1.0f, 1.0f), WeatherUtilities::formatVisibility(current.visibility));
        }

        if (showUVIndex)
        {
            ImGui::text("☀️ UV Index");
            ImGui::sameLine();
            String uvText = WeatherUtilities::formatUVIndex(current.uvIndex) +
                            " (" + WeatherUtilities::getUVIndexDescription(current.uvIndex) + ")";
            ImVec4 uvColor = getTemperatureColor(current.uvIndex, TemperatureUnit::Celsius);
            ImGui::textColored(uvColor, uvText);
        }

        ImGui::text("☁️ Cloud Cover");
        ImGui::sameLine();
        ImGui::textColored(ImVec4(0.7f, 0.9f, 1.0f, 1.0f), StringUtilities::toString(static_cast<int>(current.cloudCover)) + "%");

        ImGui::endChild();
    }

    void WeatherView::renderHourlyForecast()
    {
        WeatherData const& data = weatherService->getCurrentData();
        if (!data.isValid || data.hourlyForecast.isEmpty())
        {
            return;
        }

        ImGui::text("📊 Next 12 Hours");

        // Ultra-compact horizontal layout
        size_t const maxItems = std::min(size_t(12), data.hourlyForecast.getCount());

        for (size_t i = 0; i < maxItems; ++i)
        {
            HourlyWeather const& hourly = data.hourlyForecast[i];

            if (i > 0)
            {
                ImGui::sameLine();
            }

            ImGui::beginGroup();

            // Time
            String timeStr = formatHourlyTime(hourly.time);
            ImGui::text(timeStr);

            // Weather icon using proper image rendering
            renderWeatherIcon(hourly.condition, ImVec2(16.0f, 16.0f));

            // Temperature only
            String tempStr = WeatherUtilities::formatTemperature(hourly.temperature, weatherService->getTemperatureUnit());
            ImVec4 tempColor = getTemperatureColor(hourly.temperature, weatherService->getTemperatureUnit());
            ImGui::textColored(tempColor, tempStr);

            ImGui::endGroup();

            // Tooltip with more details
            if (ImGui::isItemHovered())
            {
                ImGui::beginTooltip();
                ImGui::text(hourly.conditionText);
                ImGui::text(String("Temperature: ") + WeatherUtilities::formatTemperature(hourly.temperature, weatherService->getTemperatureUnit()));
                ImGui::text(String("Feels like: ") + WeatherUtilities::formatTemperature(hourly.feelsLike, weatherService->getTemperatureUnit()));
                ImGui::text(String("Humidity: ") + WeatherUtilities::formatHumidity(hourly.humidity));
                ImGui::text(String("Wind: ") + WeatherUtilities::formatWindSpeed(hourly.windSpeed, weatherService->getWindSpeedUnit()));
                if (hourly.precipitation > 0)
                {
                    ImGui::textFormat("Precipitation: {:.1f} mm", hourly.precipitation);
                }
                ImGui::endTooltip();
            }
        }
    }

    void WeatherView::renderDailyForecast()
    {
        WeatherData const& data = weatherService->getCurrentData();
        if (!data.isValid || data.dailyForecast.isEmpty())
        {
            return;
        }

        ImGui::text("📅 10-Day");

        // Compact table for daily forecast
        if (ImGui::beginTable("DailyForecast", 4, ImGui::TableFlags::RowBg | ImGui::TableFlags::BordersH | ImGui::TableFlags::SizingFixedFit))
        {
            ImGui::tableSetupColumn("Day", ImGui::TableColumnFlags::WidthFixed, 60.0f);
            ImGui::tableSetupColumn("", ImGui::TableColumnFlags::WidthFixed, 90.0f);
            ImGui::tableSetupColumn("Temp", ImGui::TableColumnFlags::WidthFixed, 80.0f);
            ImGui::tableSetupColumn("Rain", ImGui::TableColumnFlags::WidthFixed, 50.0f);

            size_t const maxDays = std::min(size_t(10), data.dailyForecast.getCount());

            for (size_t i = 0; i < maxDays; ++i)
            {
                DailyWeather const& daily = data.dailyForecast[i];

                ImGui::tableNextRow();

                // Day
                ImGui::TableNextColumn();
                String dayStr = (i == 0) ? "Today" : formatDailyDate(daily.date);
                ImGui::text(dayStr);

                // Condition
                ImGui::TableNextColumn();
                renderWeatherIcon(daily.condition, ImVec2(16.0f, 16.0f));
                ImGui::sameLine();
                ImGui::text(daily.conditionText);

                // High/Low temperatures
                ImGui::TableNextColumn();
                String highTemp = WeatherUtilities::formatTemperature(daily.maxTemperature, weatherService->getTemperatureUnit());
                String lowTemp = WeatherUtilities::formatTemperature(daily.minTemperature, weatherService->getTemperatureUnit());

                ImVec4 highColor = getTemperatureColor(daily.maxTemperature, weatherService->getTemperatureUnit());
                ImVec4 lowColor = getTemperatureColor(daily.minTemperature, weatherService->getTemperatureUnit());

                ImGui::textColored(highColor, highTemp);
                ImGui::sameLine();
                ImGui::text("/");
                ImGui::sameLine();
                ImGui::textColored(lowColor, lowTemp);

                // Details
                ImGui::TableNextColumn();
                String detailsText = "UV: " + WeatherUtilities::formatUVIndex(daily.uvIndex);
                if (daily.totalPrecipitation > 0)
                {
                    detailsText += ", Rain: " + StringUtilities::toString(static_cast<int>(daily.totalPrecipitation)) + "mm";
                }
                ImGui::textDisabled(detailsText);
            }

            ImGui::endTable();
        }
    }

    void WeatherView::renderWeatherAlerts()
    {
        WeatherData const& data = weatherService->getCurrentData();
        if (data.alerts.isEmpty())
        {
            return;
        }

        UI::ScopedFont boldFont(UI::getBoldFont());
        ImGui::textColored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f), "⚠️ Weather Alerts");

        ImGui::spacing();

        for (auto const& alert : data.alerts)
        {
            ImGui::pushStyleColor(ImGui::Color::Button, ImVec4(1.0f, 0.3f, 0.3f, 0.2f));
            ImGui::pushStyleColor(ImGui::Color::ButtonHovered, ImVec4(1.0f, 0.3f, 0.3f, 0.3f));

            if (ImGui::button(alert.headline, ImVec2(-1, 0)))
            {
                // Show alert details
            }

            ImGui::popStyleColor(2);

            if (ImGui::isItemHovered())
            {
                ImGui::beginTooltip();
                ImGui::text(String("Severity: ") + alert.severity);
                ImGui::text(String("Urgency: ") + alert.urgency);
                ImGui::text(String("Effective: ") + WeatherUtilities::formatTime(alert.effective, "%m/%d %H:%M"));
                ImGui::text(String("Expires: ") + WeatherUtilities::formatTime(alert.expires, "%m/%d %H:%M"));
                ImGui::separator();
                ImGui::textWrapped(alert.description);
                ImGui::endTooltip();
            }
        }
    }

    void WeatherView::renderWeatherIcon(WeatherCondition condition, ImVec2 const& size)
    {
        auto* extensionService = MOSAIC_SERVICE(ExtensionService);

        auto pathIt = weatherIconPaths.find(condition);
        if (pathIt != weatherIconPaths.end() && imageCache != nullptr)
        {
            String extensionPath = extensionService->getExtensionPath(MOSAIC_EXTENSION_NAME);
            std::filesystem::path fullPath = std::filesystem::path(std::string(extensionPath)) / std::string(pathIt->second);

            CachedImage const* cachedImage = imageCache->getImage(fullPath.string());
            if (cachedImage != nullptr && cachedImage->textureId != 0)
            {
                ImGui::Image((void*)(intptr_t)cachedImage->textureId, size);
                return;
            }
        }

        // Fallback to emoji with better debugging
        String emoji = WeatherUtilities::getWeatherEmoji(condition);
        ImVec4 color = getConditionColor(condition);

        ImGui::pushStyleColor(ImGui::Color::Text, color);
        UI::ScopedFont largeFont(UI::getBoldFont());
        ImGui::setWindowFontScale(2.0f);
        ImGui::text(emoji);
        ImGui::setWindowFontScale(1.0f);
        ImGui::popStyleColor();
    }

    void WeatherView::renderTemperatureDisplay(double temperature, TemperatureUnit unit, ImVec2 const& size)
    {
        String tempStr = WeatherUtilities::formatTemperature(temperature, unit);
        ImVec4 tempColor = getTemperatureColor(temperature, unit);

        UI::ScopedFont largeFont(UI::getBoldFont());
        ImGui::pushStyleColor(ImGui::Color::Text, tempColor);

        // Center the temperature text
        ImVec2 textSize = ImGui::measureText(tempStr);
        ImVec2 cursorPos = ImGui::GetCursorPos();
        ImGui::SetCursorPos(ImVec2(cursorPos.x, cursorPos.y + (size.y - textSize.y) * 0.5f));

        ImGui::text(tempStr);

        ImGui::popStyleColor();
    }

    void WeatherView::renderLocationInput()
    {
        ImGui::setNextWindowPos(ImVec2(ImGui::GetItemRectMin().x, ImGui::GetItemRectMax().y));
        ImGui::setNextWindowSize(ImVec2(200, 0));

        if (ImGui::begin("##LocationInput", &showLocationInput, ImGui::WindowFlags::NoTitleBar | ImGui::WindowFlags::NoResize | ImGui::WindowFlags::AlwaysAutoResize))
        {
            if (locationInput.isEmpty())
            {
                locationInput = weatherService->getCurrentLocation();
            }

            ImGui::text("Location:");
            ImGui::setNextItemWidth(-1);

            if (ImGui::inputTextWithHint(
                    "##Location",
                    "City name or 'auto'",
                    locationInput,
                    ImGui::InputTextFlags::EnterReturnsTrue))
            {
                processLocationInput();
                showLocationInput = false;
            }

            if (ImGui::button("Update", ImVec2(-1, 0)))
            {
                processLocationInput();
                showLocationInput = false;
            }
        }
        ImGui::end();
    }

    String WeatherView::formatCurrentTime() const
    {
        auto now = std::chrono::system_clock::now();
        return WeatherUtilities::formatTime(now, "%H:%M");
    }

    String WeatherView::formatUpdateTime() const
    {
        WeatherData const& data = weatherService->getCurrentData();
        if (!data.isValid)
        {
            return "Never";
        }

        return WeatherUtilities::formatTime(data.lastFetched, "%H:%M");
    }

    String WeatherView::formatHourlyTime(std::chrono::system_clock::time_point const& time) const
    {
        return WeatherUtilities::formatTime(time, "%H:%M");
    }

    String WeatherView::formatDailyDate(std::chrono::system_clock::time_point const& date) const
    {
        return WeatherUtilities::formatDate(date, "%a");
    }

    void WeatherView::initializeWeatherIcons()
    {
        // Initialize weather icon path mappings
        weatherIconPaths[WeatherCondition::Clear] = "Images/sun.png";
        weatherIconPaths[WeatherCondition::PartlyCloudy] = "Images/small-cloud.png";
        weatherIconPaths[WeatherCondition::Cloudy] = "Images/medium-cloud.png";
        weatherIconPaths[WeatherCondition::Overcast] = "Images/large-cloud.png";
        weatherIconPaths[WeatherCondition::Mist] = "Images/fog.png";
        weatherIconPaths[WeatherCondition::Fog] = "Images/fog.png";
        weatherIconPaths[WeatherCondition::LightRain] = "Images/light-rain.png";
        weatherIconPaths[WeatherCondition::ModerateRain] = "Images/rain.png";
        weatherIconPaths[WeatherCondition::HeavyRain] = "Images/heavy-rain.png";
        weatherIconPaths[WeatherCondition::LightSnow] = "Images/light-snow.png";
        weatherIconPaths[WeatherCondition::ModerateSnow] = "Images/snow.png";
        weatherIconPaths[WeatherCondition::RainShowers] = "Images/umbrella.png";
        weatherIconPaths[WeatherCondition::HeavySnow] = "Images/snowman.png";
        weatherIconPaths[WeatherCondition::Thunderstorm] = "Images/lightning.png";
        weatherIconPaths[WeatherCondition::Unknown] = "Images/question-mark.png";
    }

    void WeatherView::preloadWeatherIcons()
    {
        auto* extensionService = MOSAIC_SERVICE(ExtensionService);

        String extensionPath = extensionService->getExtensionPath(MOSAIC_EXTENSION_NAME);
        if (extensionPath.isEmpty())
        {
            MOSAIC_LOG_WARNING("Weather", "Could not determine extension path for weather icon preloading");
            return;
        }

        MOSAIC_LOG_DEBUG("Weather", "Preloading weather icons from: {}", extensionPath);

        for (auto const& [condition, relativePath] : weatherIconPaths)
        {
            std::filesystem::path const fullPath = std::filesystem::path(std::string(extensionPath)) / std::string(relativePath);
            imageCache->preloadImage(fullPath.string());
        }

        MOSAIC_LOG_INFO("Weather", "Preloaded {} weather icons", weatherIconPaths.getCount());
    }

    void WeatherView::loadSettings()
    {
        showHourlyForecast = ExtensionSettings::get<bool>("showHourlyForecast");
        showDailyForecast = ExtensionSettings::get<bool>("showDailyForecast");
        showWeatherMap = ExtensionSettings::get<bool>("showWeatherMap");
        showCurrentConditions = ExtensionSettings::get<bool>("showCurrentConditions");
        showWeatherDetails = ExtensionSettings::get<bool>("showWeatherDetails");
        showWeatherAlerts = ExtensionSettings::get<bool>("showWeatherAlerts");
    }

    void WeatherView::saveSettings()
    {
        ExtensionSettings::set<bool>("showHourlyForecast", showHourlyForecast);
        ExtensionSettings::set<bool>("showDailyForecast", showDailyForecast);
        ExtensionSettings::set<bool>("showWeatherMap", showWeatherMap);
        ExtensionSettings::set<bool>("showCurrentConditions", showCurrentConditions);
        ExtensionSettings::set<bool>("showWeatherDetails", showWeatherDetails);
        ExtensionSettings::set<bool>("showWeatherAlerts", showWeatherAlerts);
    }

    void WeatherView::onWeatherDataUpdated(WeatherData const& data)
    {
        MOSAIC_LOG_DEBUG("Weather", "Weather data updated for {}", data.location.city);
    }

    void WeatherView::onWeatherLoadingChanged(bool isLoading)
    {
        MOSAIC_LOG_DEBUG("Weather", "Weather loading state: {}", isLoading ? "loading" : "idle");
    }

    void WeatherView::onWeatherError(String const& error)
    {
        MOSAIC_LOG_ERROR("Weather", "Weather error: {}", error);
    }

    void WeatherView::updateAnimations()
    {
        auto now = std::chrono::system_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - lastAnimationUpdate);
        lastAnimationUpdate = now;

        // Simple temperature animation
        temperatureAnimationValue += elapsed.count() * 0.001f;
        if (temperatureAnimationValue > MathUtilities::Tau)
        {
            temperatureAnimationValue -= MathUtilities::Tau;
        }
    }

    bool WeatherView::isValidLocation(String const& location) const
    {
        return !location.isEmpty() && location.getCount() <= 100;
    }

    void WeatherView::processLocationInput()
    {
        if (isValidLocation(locationInput))
        {
            weatherService->setLocation(locationInput);

            ExtensionSettings::set<String>("location", locationInput);
        }
    }
}
