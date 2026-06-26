#include "SnowfallBackground.hpp"
#include "AmbientVisualService.hpp"

#include "Mosaic/Core/MathUtilities.hpp"
#include "Mosaic/UI/ThemeManager.hpp"

#include <algorithm>

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(SnowfallBackgroundProvider)
    bool SnowfallBackground::initialize()
    {
        // Initialize random number generator
        std::random_device rd;
        rng.seed(rd());

        snowflakes.removeAll();
        snowflakes.reserve(settings.maxSnowflakes);

        lastTime = ImGui::GetTime();
        spawnTimer = 0.0f;
        globalWind = 0.0f;
        windPhase = 0.0f;

        return true;
    }

    void SnowfallBackground::finalize()
    {
        snowflakes.removeAll();
    }

    void SnowfallBackground::update(ImVec2 const& desiredSize)
    {
        currentSize = desiredSize;

        float currentTime = ImGui::GetTime();
        float deltaTime = currentTime - lastTime;
        lastTime = currentTime;

        // Clamp delta time to prevent huge jumps
        deltaTime = std::min(deltaTime, 1.0f / 30.0f);

        // Update wind effect
        windPhase += deltaTime * 0.5f;
        globalWind = std::sin(windPhase) * settings.windStrength;

        // Update spawn timer
        spawnTimer += deltaTime;

        // Spawn new snowflakes
        if (snowflakes.getCount() < settings.maxSnowflakes && spawnTimer >= 1.0f / settings.spawnRate)
        {
            spawnSnowflake();
            spawnTimer = 0.0f;
        }

        // Update existing snowflakes
        for (auto& flake : snowflakes)
        {
            updateSnowflake(flake, deltaTime);
        }

        // Remove snowflakes that are out of bounds or dead
        snowflakes.removeRange(
            std::remove_if(snowflakes.begin(), snowflakes.end(), [this](const Snowflake& flake)
                           {
                               return flake.life <= 0.0f || isOutOfBounds(flake, ImVec2(0, 0), currentSize);
                           }),
            snowflakes.end());
    }

    void SnowfallBackground::render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size)
    {
        for (const auto& flake : snowflakes)
        {
            drawSnowflake(drawList, flake, origin);
        }
    }

    void SnowfallBackground::spawnSnowflake()
    {
        if (snowflakes.getCount() >= settings.maxSnowflakes)
            return;

        Snowflake flake;

        // Random position at top of screen
        flake.position.x = floatDist(rng) * (currentSize.x + 100.0f) - 50.0f; // Spawn slightly off-screen
        flake.position.y = -20.0f;                                            // Start above screen

        // Random size
        flake.size = settings.minSize + floatDist(rng) * (settings.maxSize - settings.minSize);

        // Initial velocity (mostly downward with some horizontal drift)
        flake.velocity.x = (floatDist(rng) - 0.5f) * 5.0f;              // Light horizontal drift
        flake.velocity.y = settings.fallSpeed + floatDist(rng) * 10.0f; // Downward movement

        // Rotation properties
        flake.rotation = floatDist(rng) * Mosaic::MathUtilities::Tau; // Random starting rotation
        flake.rotationSpeed = settings.rotationSpeedMin +
                              floatDist(rng) * (settings.rotationSpeedMax - settings.rotationSpeedMin);

        // Life and animation properties
        flake.life = 1.0f;
        flake.drift = (floatDist(rng) - 0.5f) * settings.driftStrength;
        flake.driftPhase = floatDist(rng) * Mosaic::MathUtilities::Tau;

        // Determine if this is a special Christmas flake
        flake.isChristmasFlake = floatDist(rng) < settings.christmasFlakeProbability;
        flake.twinkle = 1.0f;
        flake.twinklePhase = floatDist(rng) * Mosaic::MathUtilities::Tau;

        // Generate appropriate color
        flake.color = generateSnowflakeColor(flake.isChristmasFlake);

        snowflakes.append(flake);
    }

    void SnowfallBackground::updateSnowflake(Snowflake& flake, float deltaTime)
    {
        // Update rotation
        flake.rotation += flake.rotationSpeed * deltaTime;

        // Update drift pattern
        flake.driftPhase += settings.driftSpeed * deltaTime;
        float driftOffset = std::sin(flake.driftPhase) * flake.drift * deltaTime;

        // Apply wind effect
        flake.velocity.x += globalWind * deltaTime * 0.1f;

        // Update position
        flake.position.x += (flake.velocity.x + driftOffset) * deltaTime;
        flake.position.y += flake.velocity.y * deltaTime;

        // Update twinkling for Christmas flakes
        if (flake.isChristmasFlake)
        {
            flake.twinklePhase += deltaTime * 4.0f; // Faster twinkling
            flake.twinkle = 0.7f + 0.3f * std::sin(flake.twinklePhase);
        }

        // Slight life decay (snowflakes fade very slowly)
        flake.life -= deltaTime * 0.01f; // Lives for ~100 seconds
    }

    void SnowfallBackground::drawSnowflake(ImDrawList* drawList, const Snowflake& flake, ImVec2 const& origin)
    {
        ImVec2 center = ImVec2(origin.x + flake.position.x, origin.y + flake.position.y);

        // Apply life-based alpha
        float alpha = flake.life;
        if (flake.isChristmasFlake)
        {
            alpha *= flake.twinkle; // Twinkling effect
        }

        // Create color with alpha
        ImVec4 color = ImGui::ColorConvertU32ToFloat4(flake.color);
        color.w *= alpha;
        ImU32 finalColor = ImGui::ColorConvertFloat4ToU32(color);

        // Draw the snowflake shape
        drawSnowflakeShape(drawList, center, flake.size, flake.rotation, finalColor);
    }

    void SnowfallBackground::drawSnowflakeShape(ImDrawList* drawList, ImVec2 center, float size, float rotation, ImU32 color)
    {
        // Draw a simple snowflake pattern
        const float armLength = size;
        const int numArms = 6;

        for (int i = 0; i < numArms; ++i)
        {
            float angle = rotation + (i * Mosaic::MathUtilities::Tau / numArms);
            float cosA = std::cos(angle);
            float sinA = std::sin(angle);

            // Main arm
            ImVec2 end = ImVec2(
                center.x + cosA * armLength,
                center.y + sinA * armLength);
            drawList->AddLine(center, end, color, 1.0f);

            // Small branches
            float branchLength = armLength * 0.3f;
            float branchAngle1 = angle + 0.5f;
            float branchAngle2 = angle - 0.5f;

            ImVec2 branchStart = ImVec2(
                center.x + cosA * armLength * 0.7f,
                center.y + sinA * armLength * 0.7f);

            ImVec2 branch1End = ImVec2(
                branchStart.x + std::cos(branchAngle1) * branchLength,
                branchStart.y + std::sin(branchAngle1) * branchLength);

            ImVec2 branch2End = ImVec2(
                branchStart.x + std::cos(branchAngle2) * branchLength,
                branchStart.y + std::sin(branchAngle2) * branchLength);

            drawList->AddLine(branchStart, branch1End, color, 1.0f);
            drawList->AddLine(branchStart, branch2End, color, 1.0f);
        }

        // Center dot
        drawList->AddCircleFilled(center, size * 0.15f, color);
    }

    ImU32 SnowfallBackground::generateSnowflakeColor(bool isChristmasFlake)
    {
        if (!isChristmasFlake)
        {
            // Regular white snowflakes with slight variations
            float variation = 0.9f + floatDist(rng) * 0.1f; // 0.9 to 1.0
            return ImGui::ColorConvertFloat4ToU32(ImVec4(variation, variation, variation, 0.8f));
        }
        else
        {
            // Christmas-themed colors
            float colorChoice = floatDist(rng);

            if (colorChoice < 0.33f)
            {
                // Christmas red
                return ImGui::ColorConvertFloat4ToU32(ImVec4(0.8f, 0.2f, 0.2f, 0.9f));
            }
            else if (colorChoice < 0.66f)
            {
                // Christmas green
                return ImGui::ColorConvertFloat4ToU32(ImVec4(0.2f, 0.7f, 0.3f, 0.9f));
            }
            else
            {
                // Golden yellow
                return ImGui::ColorConvertFloat4ToU32(ImVec4(1.0f, 0.8f, 0.2f, 0.9f));
            }
        }
    }

    bool SnowfallBackground::isOutOfBounds(const Snowflake& flake, ImVec2 const& origin, ImVec2 const& size)
    {
        // Remove snowflakes that have fallen below screen or drifted too far horizontally
        return flake.position.y > size.y + 50.0f || // Below screen
               flake.position.x < -100.0f ||        // Too far left
               flake.position.x > size.x + 100.0f;  // Too far right
    }
}
