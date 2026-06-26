#include "ClockView.hpp"

#include "Mosaic/Core/MathUtilities.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/ColorConversion.hpp"
#include "Mosaic/UI/ToolBarLayout.hpp"
#include "Mosaic/UI/ViewService.hpp"

namespace Mosaic
{
    ClockView::ClockView()
        : ToolView(UI::ViewLayoutFlags::ToolBar)
    {
        updateCurrentTime();
        loadSettings();
    }

    ClockView::~ClockView() = default;

    bool ClockView::initialize()
    {
        loadSettings();
        return true;
    }

    void ClockView::finalize()
    {
    }

    void ClockView::renderToolBar()
    {
        updateCurrentTime();
        loadSettings();

        if (UI::Toolbar::begin("ClockToolBar"))
        {
            UI::Toolbar::end();
        }
    }

    void ClockView::renderContent()
    {
        ImVec2 const availableSize = ImGui::getContentSize();
        ImVec2 const constrainedSize = getConstrainedWindowSize(availableSize);

        if (useFixedSize)
        {
            float windowHeight = DefaultFixedHeight;
            if (showDigitalTime)
            {
                windowHeight += ImGui::GetTextLineHeight() + ClockPadding;
            }

            ImGui::setWindowSize(ImVec2(DefaultFixedWidth, windowHeight), ImGui::Cond::FirstUseEver);
            calculateDynamicSizing(ImVec2(DefaultFixedWidth, DefaultFixedHeight));
        }
        else
        {
            ImGui::setWindowSize(constrainedSize, ImGui::Cond::FirstUseEver);

            ImVec2 calculationSize = availableSize;
            if (showDigitalTime)
            {
                calculationSize.y -= ImGui::GetTextLineHeight() + ClockPadding;
            }
            calculateDynamicSizing(calculationSize);
        }

        renderAnalogClock();

        if (showDigitalTime)
        {
            ImGui::spacing();
            renderDigitalDisplay();
        }
    }

    void ClockView::updateCurrentTime()
    {
        currentTime = std::chrono::system_clock::now();
    }

    String ClockView::formatDigitalTime() const
    {
        auto timeT = std::chrono::system_clock::to_time_t(currentTime);
        auto* localTime = std::localtime(&timeT);

        std::ostringstream oss;
        if (show24HourFormat)
        {
            oss << std::put_time(localTime, "%H:%M:%S");
        }
        else
        {
            oss << std::put_time(localTime, "%I:%M:%S %p");
        }

        return oss.str();
    }

    void ClockView::renderAnalogClock()
    {
        ImVec2 const windowSize = ImGui::getContentSize();
        ImVec2 const center = ImVec2(
            ImGui::GetCursorScreenPos().x + windowSize.x * 0.5f,
            ImGui::GetCursorScreenPos().y + currentClockRadius + ClockPadding);

        renderClockFace(center);
        renderClockNumbers(center);
        renderClockHands(center);

        // Reserve appropriate space for the clock face
        ImGui::dummy(ImVec2(0, currentClockRadius * 2.0f + ClockPadding));
    }

    void ClockView::renderClockFace(ImVec2 const& center)
    {
        using namespace Mosaic::UI;
        ImDrawList* drawList = ImGui::GetWindowDrawList();

        // Outer circle (border)
        drawList->AddCircle(center, currentClockRadius, toImU32(fromImVec4(faceBorderColor)), 64, 2.0f);

        // Inner filled circle (background)
        drawList->AddCircleFilled(center, currentClockRadius - 2.0f, toImU32(fromImVec4(faceBackgroundColor)), 64);

        // Hour markers (scale with clock size)
        float const markerScale = currentClockRadius / DefaultClockRadius;
        for (int hour = 1; hour <= 12; ++hour)
        {
            float angle = MathUtilities::degreesToRadians(hour * 30.0f - 90.0f);
            float markerLength = ((hour % 3 == 0) ? 9.0f : 8.0f) * markerScale;
            float markerWidth = ((hour % 3 == 0) ? 3.0f : 1.5f) * markerScale;

            ImVec2 const outerPos = ImVec2(
                center.x + std::cos(angle) * (currentClockRadius - 5.0f * markerScale),
                center.y + std::sin(angle) * (currentClockRadius - 5.0f * markerScale));

            ImVec2 const innerPos = ImVec2(
                center.x + std::cos(angle) * (currentClockRadius - 5.0f * markerScale - markerLength),
                center.y + std::sin(angle) * (currentClockRadius - 5.0f * markerScale - markerLength));

            drawList->AddLine(outerPos, innerPos, toImU32(fromImVec4(markersColor)), markerWidth);
        }

        // Center dot (scale with clock size)
        float const centerDotRadius = 4.0f * markerScale;
        drawList->AddCircleFilled(center, centerDotRadius, toImU32(fromImVec4(faceBorderColor)));
    }

    void ClockView::renderClockNumbers(ImVec2 const& center)
    {
        // Draw hour numbers using dynamic number radius
        for (int hour = 1; hour <= 12; ++hour)
        {
            float angle = MathUtilities::degreesToRadians(hour * 30.0f - 90.0f);

            ImVec2 const numberPos = ImVec2(
                center.x + std::cos(angle) * currentNumberRadius,
                center.y + std::sin(angle) * currentNumberRadius);

            String const numberText = StringUtilities::toString(hour);
            ImVec2 const textSize = ImGui::measureText(numberText);

            ImVec2 const adjustedPos = ImVec2(
                numberPos.x - textSize.x * 0.5f,
                numberPos.y - textSize.y * 0.5f);

            ImGui::getWindowDrawContext().addText(adjustedPos, UI::toImU32(UI::fromImVec4(numbersColor)), numberText);
        }
    }

    void ClockView::renderClockHands(ImVec2 const& center)
    {
        ImDrawList* drawList = ImGui::GetWindowDrawList();

        // Scale hand thickness with clock size
        float const handScale = currentClockRadius / DefaultClockRadius;

        // Hour hand
        float hourAngle = getHourAngle();
        ImVec2 const hourHandEnd = calculateHandPosition(center, hourAngle, currentHourHandLength);
        drawList->AddLine(center, hourHandEnd, UI::toImU32(UI::fromImVec4(hourHandColor)), 4.0f * handScale);

        // Minute hand
        float minuteAngle = getMinuteAngle();
        ImVec2 const minuteHandEnd = calculateHandPosition(center, minuteAngle, currentMinuteHandLength);
        drawList->AddLine(center, minuteHandEnd, UI::toImU32(UI::fromImVec4(minuteHandColor)), 3.0f * handScale);

        // Second hand
        float secondAngle = getSecondAngle();
        ImVec2 const secondHandEnd = calculateHandPosition(center, secondAngle, currentSecondHandLength);
        drawList->AddLine(center, secondHandEnd, UI::toImU32(UI::fromImVec4(secondHandColor)), 1.5f * handScale);
    }

    void ClockView::renderDigitalDisplay()
    {
        String const timeString = formatDigitalTime();

        // Calculate centering using window width and style padding
        ImVec2 const textSize = ImGui::measureText(timeString);
        float const windowWidth = ImGui::GetWindowWidth();
        ImGuiStyle const& style = ImGui::getStyle();

        // Account for window padding on both sides
        float const contentWidth = windowWidth - (style.WindowPadding.x * 2.0f);
        float const centeredX = style.WindowPadding.x + (contentWidth - textSize.x) * 0.5f;
        ImGui::SetCursorPosX(centeredX);

        ImGui::pushStyleColor(ImGui::Color::Text, digitalTextColor);
        ImGui::text(timeString);
        ImGui::popStyleColor();
    }

    float ClockView::getHourAngle() const
    {
        auto timeT = std::chrono::system_clock::to_time_t(currentTime);
        auto* localTime = std::localtime(&timeT);

        // Calculate hour angle (including minutes for smooth movement)
        float hour = localTime->tm_hour % 12;
        float minute = localTime->tm_min;
        float hourAngle = MathUtilities::degreesToRadians((hour + minute / 60.0f) * 30.0f - 90.0f);

        return hourAngle;
    }

    float ClockView::getMinuteAngle() const
    {
        auto timeT = std::chrono::system_clock::to_time_t(currentTime);
        auto* localTime = std::localtime(&timeT);

        // Calculate minute angle (including seconds for smooth movement)
        float minute = localTime->tm_min;
        float second = localTime->tm_sec;
        float minuteAngle = MathUtilities::degreesToRadians((minute + second / 60.0f) * 6.0f - 90.0f);

        return minuteAngle;
    }

    float ClockView::getSecondAngle() const
    {
        auto timeT = std::chrono::system_clock::to_time_t(currentTime);
        auto* localTime = std::localtime(&timeT);

        float second = localTime->tm_sec;
        float secondAngle = MathUtilities::degreesToRadians(second * 6.0f - 90.0f);

        return secondAngle;
    }

    ImVec2 ClockView::calculateHandPosition(ImVec2 const& center, float angle, float length) const
    {
        return ImVec2(
            center.x + std::cos(angle) * length,
            center.y + std::sin(angle) * length);
    }


    void ClockView::loadSettings()
    {
        showDigitalTime = ExtensionSettings::get<bool>("showDigitalTime");
        show24HourFormat = ExtensionSettings::get<bool>("show24HourFormat");
        useFixedSize = ExtensionSettings::get<bool>("useFixedSize");
        customWidth = ExtensionSettings::get<int>("customWidth");
        customHeight = ExtensionSettings::get<int>("customHeight");

        faceBackgroundColor = UI::toImVec4(ExtensionSettings::get<Color>("faceBackgroundColor"));
        faceBorderColor = UI::toImVec4(ExtensionSettings::get<Color>("faceBorderColor"));
        hourHandColor = UI::toImVec4(ExtensionSettings::get<Color>("hourHandColor"));
        minuteHandColor = UI::toImVec4(ExtensionSettings::get<Color>("minuteHandColor"));
        secondHandColor = UI::toImVec4(ExtensionSettings::get<Color>("secondHandColor"));
        numbersColor = UI::toImVec4(ExtensionSettings::get<Color>("numbersColor"));
        markersColor = UI::toImVec4(ExtensionSettings::get<Color>("markersColor"));
        digitalTextColor = UI::toImVec4(ExtensionSettings::get<Color>("digitalTextColor"));
    }

    void ClockView::onSettingsButtonClicked()
    {
        UI::ViewService* viewService = MOSAIC_SERVICE(UI::ViewService);
        if (viewService)
        {
            viewService->openViewWith("tool.settings", MOSAIC_EXTENSION_NAME);
        }
    }

    void ClockView::calculateDynamicSizing(ImVec2 const& availableSize)
    {
        // Calculate clock radius based on available space
        // Use View's getToolBarHeight() which accounts for proper padding to prevent cropping
        float const toolbarHeight = 30.0f; // Fixed toolbar height
        float const availableForClock = availableSize.y - toolbarHeight - (ClockPadding * 2.0f);

        // Calculate effective dimensions for the analog clock
        // Don't subtract digital display height - let it be rendered in addition to the clock space
        float const effectiveHeight = availableForClock;
        float const effectiveWidth = availableSize.x - (ClockPadding * 2.0f);

        // Use the smaller dimension to determine radius, ensuring it fits
        float const maxRadius = std::min(effectiveWidth, effectiveHeight) * 0.4f;
        currentClockRadius = std::max(MinClockRadius, std::min(MaxClockRadius, maxRadius));

        // Calculate hand lengths proportional to radius
        currentHourHandLength = currentClockRadius * 0.5f;
        currentMinuteHandLength = currentClockRadius * 0.75f;
        currentSecondHandLength = currentClockRadius * 0.85f;
        currentNumberRadius = currentClockRadius * 0.85f;
    }

    ImVec2 ClockView::getConstrainedWindowSize(ImVec2 const& availableSize) const
    {
        if (useFixedSize)
        {
            return ImVec2(DefaultFixedWidth, DefaultFixedHeight);
        }

        // In custom size mode, use the full available space without artificial constraints
        float windowWidth = availableSize.x;
        float windowHeight = availableSize.y;

        // Account for digital display in custom size mode
        if (showDigitalTime)
        {
            windowHeight += ImGui::GetTextLineHeight() + ClockPadding;
        }

        // Only ensure minimum size to prevent unusably small windows
        float const minSize = MinClockRadius * 2.0f + ClockPadding * 4.0f;

        return ImVec2(
            std::max(minSize, windowWidth),
            std::max(minSize, windowHeight));
    }
}
