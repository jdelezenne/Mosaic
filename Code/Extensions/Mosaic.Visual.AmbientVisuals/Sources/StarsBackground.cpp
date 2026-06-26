#include "StarsBackground.hpp"
#include "AmbientVisualService.hpp"
#include "Mosaic/Core/MathUtilities.hpp"
#include "Mosaic/UI/ThemeManager.hpp"

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(StarsBackgroundProvider)
    bool StarsBackground::initialize()
    {
        return true;
    }

    void StarsBackground::finalize()
    {
        stars.removeAll();
    }

    void StarsBackground::generateStars(ImVec2 const& size)
    {
        stars.removeAll();

        // Generate stars based on area
        int starCount = static_cast<int>((size.x * size.y) / 8000.0f); // Roughly 1 star per 8000 pixels
        starCount = std::max(50, std::min(starCount, 500));            // Clamp between 50 and 500 stars

        std::uniform_real_distribution<float> xDist(0.0f, size.x);
        std::uniform_real_distribution<float> yDist(0.0f, size.y);
        std::uniform_real_distribution<float> brightnessDist(0.2f, 1.0f);
        std::uniform_real_distribution<float> phaseDist(0.0f, Mosaic::MathUtilities::Tau); // 0 to 2π
        std::uniform_real_distribution<float> speedDist(0.5f, 2.0f);
        std::uniform_real_distribution<float> sizeDist(1.0f, 3.0f);

        for (int i = 0; i < starCount; ++i)
        {
            Star star;
            star.x = xDist(rng);
            star.y = yDist(rng);
            star.brightness = brightnessDist(rng);
            star.twinklePhase = phaseDist(rng);
            star.twinkleSpeed = speedDist(rng);
            star.size = sizeDist(rng);
            stars.append(star);
        }

        lastSize = size;
    }

    void StarsBackground::update(ImVec2 const& desiredSize)
    {
        double const now = ImGui::GetTime();
        if (lastUpdateTime == 0.0)
        {
            lastUpdateTime = now;
        }
        float const dt = static_cast<float>(now - lastUpdateTime);
        lastUpdateTime = now;
        animationTime += dt;

        // Regenerate stars if size changed significantly
        if (stars.isEmpty() ||
            std::abs(desiredSize.x - lastSize.x) > 10.0f ||
            std::abs(desiredSize.y - lastSize.y) > 10.0f)
        {
            generateStars(desiredSize);
        }

        // Update star twinkle phases
        for (Star& star : stars)
        {
            star.twinklePhase += dt * star.twinkleSpeed;
        }
    }

    void StarsBackground::render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size)
    {
        // Get accent color for stars
        ImVec4 accentColor = ThemeManager::get().getAccentColor();

        // Create star colors (white/accent mix)
        ImU32 starColor1 = ImGui::ColorConvertFloat4ToU32(ImVec4(1.0f, 1.0f, 1.0f, 1.0f)); // Pure white
        ImU32 starColor2 = ImGui::ColorConvertFloat4ToU32(accentColor);                    // Accent color
        ImU32 starColor3 = ImGui::ColorConvertFloat4ToU32(ImVec4(
            accentColor.x * 0.8f + 0.2f,
            accentColor.y * 0.8f + 0.2f,
            accentColor.z * 0.8f + 0.2f,
            1.0f)); // Lighter accent

        for (Star const& star : stars)
        {
            // Calculate twinkling brightness
            float twinkle = (std::sin(star.twinklePhase) + 1.0f) * 0.5f; // 0 to 1
            float finalBrightness = star.brightness * (0.3f + 0.7f * twinkle);

            ImVec2 starPos(origin.x + star.x, origin.y + star.y);

            // Choose star color based on brightness and position
            ImU32 currentStarColor;
            if (finalBrightness > 0.8f)
            {
                currentStarColor = starColor1; // Bright white
            }
            else if (finalBrightness > 0.5f)
            {
                currentStarColor = starColor3; // Light accent
            }
            else
            {
                currentStarColor = starColor2; // Pure accent
            }

            // Apply brightness to alpha
            ImU32 colorWithAlpha = (currentStarColor & 0x00FFFFFF) | (static_cast<ImU32>(finalBrightness * 255.0f) << 24);

            // Draw star based on size
            if (star.size >= 2.5f)
            {
                // Large stars - draw as cross pattern
                float halfSize = star.size * 0.5f;
                drawList->AddLine(
                    ImVec2(starPos.x - halfSize, starPos.y),
                    ImVec2(starPos.x + halfSize, starPos.y),
                    colorWithAlpha,
                    1.0f);
                drawList->AddLine(
                    ImVec2(starPos.x, starPos.y - halfSize),
                    ImVec2(starPos.x, starPos.y + halfSize),
                    colorWithAlpha,
                    1.0f);
            }
            else if (star.size >= 1.5f)
            {
                // Medium stars - draw as small filled circle
                drawList->AddCircleFilled(starPos, star.size, colorWithAlpha, 4);
            }
            else
            {
                // Small stars - single pixel
                drawList->AddRectFilled(starPos, ImVec2(starPos.x + 1, starPos.y + 1), colorWithAlpha);
            }
        }
    }
}
