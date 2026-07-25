#pragma once

#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/UI/ToolView.hpp"

#include <chrono>

namespace Mosaic
{
    class ClockView final : public UI::ToolView
    {
    private:
        // Clock state
        std::chrono::system_clock::time_point currentTime;
        bool showDigitalTime;
        bool show24HourFormat;
        bool useFixedSize;
        int customWidth;
        int customHeight;

        // Color settings
        ImVec4 faceBackgroundColor;
        ImVec4 faceBorderColor;
        ImVec4 hourHandColor;
        ImVec4 minuteHandColor;
        ImVec4 secondHandColor;
        ImVec4 numbersColor;
        ImVec4 markersColor;
        ImVec4 digitalTextColor;

        // UI constants
        static constexpr float DefaultClockRadius = 120.0f;
        static constexpr float MinClockRadius = 60.0f;
        static constexpr float MaxClockRadius = 300.0f;
        static constexpr float ClockPadding = 20.0f;
        static constexpr float DefaultFixedWidth = 300.0f;
        static constexpr float DefaultFixedHeight = 350.0f;

        // Dynamic sizing
        float currentClockRadius;
        float currentHourHandLength;
        float currentMinuteHandLength;
        float currentSecondHandLength;
        float currentNumberRadius;

    public:
        ClockView();
        ~ClockView() override;

        bool initialize() override;
        void finalize() override;

    protected:
        void renderToolBar() override;
        void renderContent() override;

    private:
        // Time utilities
        void updateCurrentTime();
        String formatDigitalTime() const;

        // Clock face rendering
        void renderAnalogClock();
        void renderClockFace(ImVec2 const& center);
        void renderClockNumbers(ImVec2 const& center);
        void renderClockHands(ImVec2 const& center);
        void renderDigitalDisplay();

        // Hand calculation utilities
        float getHourAngle() const;
        float getMinuteAngle() const;
        float getSecondAngle() const;
        ImVec2 calculateHandPosition(ImVec2 const& center, float angle, float length) const;

        // Settings
        void loadSettings();
        void onSettingsButtonClicked();

        // Sizing utilities
        void calculateDynamicSizing(ImVec2 const& availableSize);
        ImVec2 getConstrainedWindowSize(ImVec2 const& availableSize) const;
    };
}
