#include "Mosaic/UI/LoadingSpinner.hpp"

#include "Mosaic/Core/MathUtilities.hpp"

namespace Mosaic
{
    LoadingSpinner::LoadingSpinner(SpinnerStyle spinnerStyle)
        : style(spinnerStyle)
    {
    }

    void LoadingSpinner::update()
    {
        double const now = ImGui::GetTime();
        if (lastUpdateTime == 0.0)
        {
            lastUpdateTime = now;
            return;
        }

        double const deltaTime = now - lastUpdateTime;
        animationTime += static_cast<float>(deltaTime * speed);
        lastUpdateTime = now;

        // Keep animation time in reasonable bounds to prevent precision issues
        while (animationTime >= Mosaic::MathUtilities::Tau)
        {
            animationTime -= Mosaic::MathUtilities::Tau;
        }
    }

    void LoadingSpinner::render(ImVec2 const& center, float radius) const
    {
        ImU32 const color = getDefaultColor();
        render(center, radius, color);
    }

    void LoadingSpinner::render(ImVec2 const& center, float radius, ImU32 color) const
    {
        switch (style)
        {
            case SpinnerStyle::RotatingDots:
                renderRotatingDots(center, radius, color);
                break;
            case SpinnerStyle::SpinningArc:
                renderSpinningArc(center, radius, color);
                break;
            case SpinnerStyle::TypingDots:
                renderTypingDots(center, radius, color);
                break;
        }
    }

    void LoadingSpinner::setStyle(SpinnerStyle spinnerStyle)
    {
        style = spinnerStyle;
    }

    SpinnerStyle LoadingSpinner::getStyle() const
    {
        return style;
    }

    void LoadingSpinner::setSpeed(float rotationsPerSecond)
    {
        speed = rotationsPerSecond;
    }

    void LoadingSpinner::setDotsConfiguration(int count, float radius)
    {
        dotCount = std::max(3, count);  // Minimum 3 dots for visual effect
        dotRadius = std::max(0.5f, radius);
    }

    void LoadingSpinner::setArcConfiguration(float thickness, float length)
    {
        arcThickness = std::max(1.0f, thickness);
        arcLength = std::max(0.5f, std::min(length, 6.0f));  // Reasonable range for arc length
    }

    void LoadingSpinner::setTypingDotsConfiguration(float spacing, float cycleDuration)
    {
        dotSpacing = std::max(4.0f, spacing);
        typingCycleDuration = std::max(0.5f, cycleDuration);
    }

    void LoadingSpinner::renderRotatingDots(ImVec2 const& center, float radius, ImU32 color) const
    {
        ImDrawList* drawList = ImGui::GetWindowDrawList();
        if (!drawList)
        {
            return;
        }

        float const angleStep = Mosaic::MathUtilities::Tau / dotCount;

        for (int i = 0; i < dotCount; ++i)
        {
            float const angle = animationTime + i * angleStep;
            float const x = center.x + radius * std::cos(angle);
            float const y = center.y + radius * std::sin(angle);

            // Create fading effect - dots fade in as they approach the "lead" position
            float const normalizedAngle = std::fmod(angle, Mosaic::MathUtilities::Tau);
            float const fadePosition = normalizedAngle / Mosaic::MathUtilities::Tau;

            // Create a fade that peaks at angle 0 and fades toward the back
            float const alpha = 0.2f + 0.8f * (1.0f - fadePosition);

            // Apply alpha to color
            ImU32 const fadedColor = (color & 0x00FFFFFF) | (static_cast<ImU32>(alpha * 255.0f) << 24);

            drawList->AddCircleFilled(ImVec2(x, y), dotRadius, fadedColor);
        }
    }

    void LoadingSpinner::renderSpinningArc(ImVec2 const& center, float radius, ImU32 color) const
    {
        ImDrawList* drawList = ImGui::GetWindowDrawList();
        if (!drawList)
        {
            return;
        }

        float const startAngle = animationTime;

        // Draw arc as multiple line segments for smooth appearance
        constexpr int segments = 32;
        float const angleRange = arcLength;
        float const angleStep = angleRange / segments;

        ImVec2 prevPoint{};
        bool hasPrevPoint = false;

        for (int i = 0; i <= segments; ++i)
        {
            float const segmentAngle = startAngle + i * angleStep;
            float const x = center.x + radius * std::cos(segmentAngle);
            float const y = center.y + radius * std::sin(segmentAngle);

            ImVec2 const currentPoint{x, y};

            if (hasPrevPoint)
            {
                // Create fading effect along the arc
                float const progress = static_cast<float>(i) / segments;
                float const alpha = 0.3f + 0.7f * progress;  // Fade from back to front
                ImU32 const fadedColor = (color & 0x00FFFFFF) | (static_cast<ImU32>(alpha * 255.0f) << 24);

                drawList->AddLine(prevPoint, currentPoint, fadedColor, arcThickness);
            }

            prevPoint = currentPoint;
            hasPrevPoint = true;
        }
    }

    void LoadingSpinner::renderTypingDots(ImVec2 const& center, float radius, ImU32 color) const
    {
        ImDrawList* drawList = ImGui::GetWindowDrawList();
        if (!drawList)
        {
            return;
        }

        // Animation cycle: dots appear sequentially, then all fade out together
        // Each dot has a phase offset in the animation
        constexpr int numDots = 3;
        constexpr float dotAppearDuration = 0.2f;   // Time for each dot to appear
        constexpr float allVisibleDuration = 0.4f;  // Time all dots are visible
        constexpr float fadeOutDuration = 0.3f;     // Time for all dots to fade out

        // Calculate normalized time within the cycle (0.0 to 1.0)
        float const cycleTime = std::fmod(animationTime / typingCycleDuration, 1.0f);

        // Calculate phase boundaries
        float const appearPhaseEnd = (numDots * dotAppearDuration) / typingCycleDuration;
        float const visiblePhaseEnd = appearPhaseEnd + (allVisibleDuration / typingCycleDuration);

        // Position dots horizontally
        float const totalWidth = (numDots - 1) * dotSpacing;
        float const startX = center.x - totalWidth * 0.5f;

        for (int i = 0; i < numDots; ++i)
        {
            float const dotX = startX + i * dotSpacing;
            ImVec2 const dotCenter{dotX, center.y};

            float alpha = 0.0f;

            if (cycleTime <= appearPhaseEnd)
            {
                // Dots appear phase - each dot appears at its designated time
                float const dotAppearTime = (i * dotAppearDuration) / typingCycleDuration;
                if (cycleTime >= dotAppearTime)
                {
                    float const appearProgress = (cycleTime - dotAppearTime) / (dotAppearDuration / typingCycleDuration);
                    alpha = std::min(1.0f, appearProgress * 3.0f);  // Quick fade in
                }
            }
            else if (cycleTime <= visiblePhaseEnd)
            {
                // All visible phase - all dots are fully visible
                alpha = 1.0f;
            }
            else
            {
                // Fade out phase - all dots fade out together
                float const fadeProgress = (cycleTime - visiblePhaseEnd) / (fadeOutDuration / typingCycleDuration);
                alpha = std::max(0.0f, 1.0f - fadeProgress);
            }

            if (alpha > 0.0f)
            {
                // Apply alpha to color
                ImU32 const fadedColor = (color & 0x00FFFFFF) | (static_cast<ImU32>(alpha * 255.0f) << 24);
                drawList->AddCircleFilled(dotCenter, radius, fadedColor);
            }
        }
    }

    ImU32 LoadingSpinner::getDefaultColor() const
    {
        // Use ImGui's text color for theme consistency
        ImVec4 const textColor = ImGui::getStyleColorVec4(ImGui::Color::Text);
        return ImGui::ColorConvertFloat4ToU32(textColor);
    }

    // Static spinner instances for convenience function
    namespace
    {
        HashMap<String, LoadingSpinner> staticSpinners;
    }

    void renderLoadingSpinner(char const* label, ImVec2 const& center, float radius, SpinnerStyle style)
    {
        if (!label)
        {
            return;
        }

        String const key{label};
        auto& spinner = staticSpinners[key];

        // Update configuration if needed
        if (spinner.getStyle() != style)
        {
            spinner.setStyle(style);
        }

        spinner.update();
        spinner.render(center, radius);
    }
}
