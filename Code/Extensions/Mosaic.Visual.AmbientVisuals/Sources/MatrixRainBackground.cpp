#include "MatrixRainBackground.hpp"

#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"

#include <algorithm>

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(MatrixRainProvider)
    bool MatrixRainBackground::initialize()
    {
        // Initialize random number generator
        std::random_device rd;
        rng.seed(rd());

        // Set up character distribution (ASCII only)
        charDist = std::uniform_int_distribution<int>(0, StringUtilities::length(matrixChars) - 1);

        lastTime = ImGui::GetTime();
        initializeColumns();

        return true;
    }

    void MatrixRainBackground::finalize()
    {
        columns.removeAll();
    }

    void MatrixRainBackground::update(ImVec2 const& desiredSize)
    {
        currentSize = desiredSize;

        fontSize = ExtensionSettings::get<float>("matrixrain.fontSize");
        settings.maxSpeed = ExtensionSettings::get<float>("matrixrain.speed");
        settings.minSpeed = settings.maxSpeed * 0.5f;  // Min speed is half of max speed

        // Calculate column spacing automatically based on font size
        // Use slightly wider spacing than character width for better visual separation
        settings.columnSpacing = fontSize * 1.0f;  // 1:1 ratio with font size for tight spacing

        // Update character spacing based on font size for proportional trails
        settings.characterSpacing = fontSize * 1.3f;

        if (settings.characterSpacing == 0.0f || settings.columnSpacing == 0.0f)
        {
            return;
        }

        float currentTime = ImGui::GetTime();
        float deltaTime = currentTime - lastTime;
        lastTime = currentTime;

        // Clamp delta time to prevent huge jumps
        deltaTime = std::min(deltaTime, 1.0f / 30.0f);

        // Reinitialize columns if size changed significantly
        if (columns.isEmpty() || std::abs(currentSize.x - (columns.getCount() * settings.columnSpacing)) > 50.0f)
        {
            initializeColumns();
        }

        // Update all columns
        for (auto& column : columns)
        {
            updateColumn(column, deltaTime);
        }
    }

    void MatrixRainBackground::render(ImDrawList* drawList, ImVec2 const& origin, [[maybe_unused]] ImVec2 const& size)
    {
        if (settings.characterSpacing == 0.0f || settings.columnSpacing == 0.0f)
        {
            return;
        }

        for (const auto& column : columns)
        {
            renderColumn(drawList, column, origin);
        }
    }

    void MatrixRainBackground::initializeColumns()
    {
        columns.removeAll();

        if (currentSize.x <= 0)
            return;

        int numColumns = static_cast<int>(currentSize.x / settings.columnSpacing);
        columns.reserve(numColumns);

        for (int i = 0; i < numColumns; ++i)
        {
            MatrixColumn column;
            column.x = i * settings.columnSpacing + settings.columnSpacing * 0.5f;
            column.headY = -floatDist(rng) * 100.0f - 50.0f;  // Start above screen
            column.speed = settings.minSpeed + floatDist(rng) * (settings.maxSpeed - settings.minSpeed);
            column.trailLength = settings.minTrailLength + floatDist(rng) * (settings.maxTrailLength - settings.minTrailLength);
            column.spawnTimer = 0.0f;
            column.spawnDelay = 1.0f / settings.spawnRate;
            column.isActive = floatDist(rng) > 0.2f;  // 80% chance to be active initially
            column.pauseTimer = 0.0f;
            column.nextPauseDelay = settings.minPauseTime + floatDist(rng) * (settings.maxPauseTime - settings.minPauseTime);

            columns.append(column);
        }
    }

    void MatrixRainBackground::updateColumn(MatrixColumn& column, float deltaTime)
    {
        if (!column.isActive)
        {
            // Column is paused
            column.pauseTimer -= deltaTime;
            if (column.pauseTimer <= 0.0f)
            {
                column.isActive = true;
                column.headY = -50.0f;  // Reset to above screen
                column.characters.removeAll();
                column.charAges.removeAll();
                column.nextPauseDelay = settings.minPauseTime + floatDist(rng) * (settings.maxPauseTime - settings.minPauseTime);
            }

            return;
        }

        // Move the head down
        column.headY += column.speed * deltaTime;

        // Spawn new characters at the head
        column.spawnTimer += deltaTime;
        if (column.spawnTimer >= column.spawnDelay)
        {
            spawnCharacterInColumn(column);
            column.spawnTimer = 0.0f;
        }

        // Update character ages and apply glitch effects
        for (size_t i = 0; i < column.charAges.getCount(); ++i)
        {
            column.charAges[i] += deltaTime * settings.fadeSpeed;

            // Random glitch effect - change characters occasionally
            if (floatDist(rng) < settings.glitchChance * deltaTime)
            {
                glitchCharacter(column, static_cast<int>(i));
            }
        }

        // Remove old characters that have faded out OR are too far behind
        while (!column.charAges.isEmpty() &&
               (column.charAges.back() > 4.0f || column.characters.getCount() > static_cast<size_t>(column.trailLength * 3)))
        {
            column.characters.removeLast();
            column.charAges.removeLast();
        }

        // Check if column should restart from top
        if (column.headY > currentSize.y + 100.0f)
        {
            // Reset column to start from top again
            column.headY = -floatDist(rng) * 100.0f - 50.0f;
            column.characters.removeAll();
            column.charAges.removeAll();
            column.speed = settings.minSpeed + floatDist(rng) * (settings.maxSpeed - settings.minSpeed);
            column.trailLength = settings.minTrailLength + floatDist(rng) * (settings.maxTrailLength - settings.minTrailLength);
        }

        // Occasional pauses for variety
        if (floatDist(rng) < settings.pauseProbability * deltaTime)
        {
            column.isActive = false;
            column.pauseTimer = column.nextPauseDelay;
        }
    }

    void MatrixRainBackground::spawnCharacterInColumn(MatrixColumn& column)
    {
        column.characters.insert(column.characters.begin(), getRandomCharacter());
        column.charAges.insert(column.charAges.begin(), 0.0f);
    }

    void MatrixRainBackground::renderColumn(ImDrawList* drawList, const MatrixColumn& column, ImVec2 const& origin)
    {
        if (column.characters.isEmpty())
            return;

        for (size_t i = 0; i < column.characters.getCount(); ++i)
        {
            float charY = column.headY - i * settings.characterSpacing;

            // Skip characters that are off-screen
            if (charY < -20.0f || charY > currentSize.y + 20.0f)
                continue;

            ImVec2 charPos = ImVec2(origin.x + column.x, origin.y + charY);

            // Determine if this is the head character
            bool isHead = (i == 0);

            // Get color based on age and position
            ImU32 color = getCharacterColor(column.charAges[i], isHead);

            // Draw the character
            char charStr[2] = {column.characters[i], '\0'};
            drawList->AddText(ImGui::GetFont(), fontSize, charPos, color, charStr);
        }
    }

    char MatrixRainBackground::getRandomCharacter()
    {
        int randomIndex = charDist(rng) % StringUtilities::length(matrixChars);
        return matrixChars[randomIndex];
    }

    ImU32 MatrixRainBackground::getCharacterColor(float age, bool isHead)
    {
        ImVec4 color;

        if (isHead)
        {
            // Head character - bright white/green with full opacity
            color = ImVec4(0.9f, 1.0f, 0.9f, 1.0f);
        }
        else
        {
            // Trail characters - green with smooth fading based on age
            float alpha = std::max(0.0f, 1.0f - (age * 1.2f));  // Smoother fade curve
            alpha = alpha * alpha;                              // Quadratic fade for better blending

            // Create green intensity based on age
            float intensity = 0.2f + (1.0f - age) * 0.8f;
            intensity = std::max(0.1f, intensity);

            color = ImVec4(0.0f, intensity, intensity * 0.2f, alpha);

            // Vary the green shades for depth
            if (age < 0.2f)
            {
                color.y = std::min(1.0f, color.y * 1.3f);  // Brighter green for recent characters
            }
            else if (age > 0.6f)
            {
                color.y *= 0.6f;             // Dimmer green for older characters
                color.x = intensity * 0.1f;  // Very slight yellow tint
            }
        }

        return ImGui::ColorConvertFloat4ToU32(color);
    }

    void MatrixRainBackground::glitchCharacter(MatrixColumn& column, int charIndex)
    {
        if (charIndex >= 0 && charIndex < static_cast<int>(column.characters.getCount()))
        {
            column.characters[charIndex] = getRandomCharacter();
        }
    }

}
