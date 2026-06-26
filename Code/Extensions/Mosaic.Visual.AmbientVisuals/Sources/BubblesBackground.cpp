#include "BubblesBackground.hpp"
#include "AmbientVisualService.hpp"
#include "Mosaic/Core/MathUtilities.hpp"
#include "Mosaic/UI/ThemeManager.hpp"

#include <algorithm>
#include <cmath>

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(BubblesBackgroundProvider)
    bool BubblesBackground::initialize()
    {
        // Initialize random number generator
        std::random_device rd;
        rng.seed(rd());

        bubbles.removeAll();
        bubbles.reserve(settings.maxBubbles);

        lastTime = ImGui::GetTime();
        spawnTimer = 0.0f;

        return true;
    }

    void BubblesBackground::finalize()
    {
        bubbles.removeAll();
    }

    void BubblesBackground::update(ImVec2 const& desiredSize)
    {
        currentSize = desiredSize;

        float currentTime = ImGui::GetTime();
        float deltaTime = currentTime - lastTime;
        lastTime = currentTime;

        // Clamp delta time to prevent huge jumps
        deltaTime = std::min(deltaTime, 1.0f / 30.0f);

        // Update spawn timer
        spawnTimer += deltaTime;

        // Spawn new bubbles
        if (bubbles.getCount() < static_cast<size_t>(settings.maxBubbles) && spawnTimer >= 1.0f / settings.spawnRate)
        {
            spawnBubble();
            spawnTimer = 0.0f;
        }

        // Update existing bubbles
        for (auto& bubble : bubbles)
        {
            updateBubble(bubble, deltaTime);
        }

        // Remove dead bubbles (popped or out of bounds)
        bubbles.removeRange(
            std::remove_if(bubbles.begin(), bubbles.end(), [this](const Bubble& bubble)
                           {
                               return bubble.life <= 0.0f ||
                                      isOutOfBounds(bubble, currentSize) ||
                                      (bubble.popping && bubble.popPhase >= 1.0f);
                           }),
            bubbles.end());
    }

    void BubblesBackground::render(ImDrawList* drawList, [[maybe_unused]] ImVec2 const& origin, [[maybe_unused]] ImVec2 const& size)
    {
        for (const auto& bubble : bubbles)
        {
            drawBubble(drawList, bubble);
        }
    }

    void BubblesBackground::spawnBubble()
    {
        if (bubbles.getCount() >= static_cast<size_t>(settings.maxBubbles))
        {
            return;
        }

        Bubble bubble;

        // Random position at bottom of screen
        bubble.position.x = floatDist(rng) * currentSize.x;
        bubble.position.y = currentSize.y + 20.0f; // Start slightly below screen

        // Random radius
        bubble.radius = settings.minRadius + floatDist(rng) * (settings.maxRadius - settings.minRadius);

        // Initial velocity (slight random horizontal, upward vertical)
        bubble.velocity.x = (floatDist(rng) - 0.5f) * 10.0f;   // Random horizontal drift
        bubble.velocity.y = -(20.0f + floatDist(rng) * 15.0f); // Upward movement

        // Life and animation properties
        bubble.life = 1.0f;
        bubble.wobble = floatDist(rng) * Mosaic::MathUtilities::Tau; // Random phase
        bubble.wobbleOffset = floatDist(rng) * 2.0f;                 // Random wobble timing
        bubble.popping = false;
        bubble.popPhase = 0.0f;

        // Random bubble color (subtle tints)
        bubble.color = generateBubbleColor();

        bubbles.append(bubble);
    }

    void BubblesBackground::updateBubble(Bubble& bubble, float deltaTime)
    {
        if (bubble.popping)
        {
            // Pop animation
            bubble.popPhase += deltaTime * 3.0f; // Pop over ~0.33 seconds
            return;
        }

        // Random chance to start popping
        if (floatDist(rng) < settings.popProbability)
        {
            bubble.popping = true;
            return;
        }

        // Physics simulation

        // Buoyancy force (main upward movement)
        bubble.velocity.y -= settings.buoyancy * deltaTime;

        // Slight gravity effect (makes movement more realistic)
        bubble.velocity.y += settings.gravityEffect * deltaTime;

        // Air resistance
        bubble.velocity.x *= (1.0f - settings.airResistance * deltaTime);
        bubble.velocity.y *= (1.0f - settings.airResistance * deltaTime * 0.3f); // Less vertical drag

        // Apply wobble (horizontal sine wave movement)
        bubble.wobble += settings.wobbleSpeed * deltaTime;
        float wobbleForce = std::sin(bubble.wobble + bubble.wobbleOffset) * settings.wobbleStrength;
        bubble.velocity.x += wobbleForce * deltaTime * 10.0f;

        // Update position
        bubble.position.x += bubble.velocity.x * deltaTime;
        bubble.position.y += bubble.velocity.y * deltaTime;

        // Age the bubble (very slow decay)
        bubble.life -= deltaTime * 0.05f; // Lives for ~20 seconds
    }

    void BubblesBackground::drawBubble(ImDrawList* drawList, const Bubble& bubble)
    {
        ImVec2 center = bubble.position;
        float radius = bubble.radius;

        if (bubble.popping)
        {
            // Pop animation - bubble expands and fades
            float popScale = 1.0f + bubble.popPhase * 0.8f;
            float popAlpha = 1.0f - bubble.popPhase;

            radius *= popScale;

            // Create popping color with fade
            ImVec4 popColor = ImGui::ColorConvertU32ToFloat4(bubble.color);
            popColor.w *= popAlpha * 0.3f;

            // Draw expanded, fading bubble
            drawList->AddCircle(center, radius, ImGui::ColorConvertFloat4ToU32(popColor), 16, 1.5f);
            return;
        }

        // Normal bubble rendering
        float alpha = bubble.life * 0.4f; // Semi-transparent

        // Create bubble colors
        ImVec4 bubbleColor = ImGui::ColorConvertU32ToFloat4(bubble.color);
        bubbleColor.w = alpha;

        ImVec4 highlightColor = ImVec4(1.0f, 1.0f, 1.0f, alpha * 0.8f);

        // Draw bubble body (filled circle with low alpha)
        drawList->AddCircleFilled(center, radius, ImGui::ColorConvertFloat4ToU32(bubbleColor));

        // Draw bubble outline
        drawList->AddCircle(center, radius, ImGui::ColorConvertFloat4ToU32(bubbleColor), 16, 1.0f);

        // Draw highlight (small white circle for shine effect)
        ImVec2 highlightPos = ImVec2(center.x - radius * 0.3f, center.y - radius * 0.3f);
        float highlightRadius = radius * 0.3f;
        drawList->AddCircleFilled(highlightPos, highlightRadius, ImGui::ColorConvertFloat4ToU32(highlightColor));
    }

    ImU32 BubblesBackground::generateBubbleColor()
    {
        // Get theme accent color for subtle tinting
        ImVec4 accent = ThemeManager::get().getAccentColor();

        // Create subtle bubble colors
        ImVec4 bubbleColor;

        float colorChoice = floatDist(rng);

        if (colorChoice < 0.4f)
        {
            // Clear/white bubbles
            bubbleColor = ImVec4(1.0f, 1.0f, 1.0f, 0.3f);
        }
        else if (colorChoice < 0.7f)
        {
            // Subtle accent tint
            bubbleColor = ImVec4(
                0.8f + accent.x * 0.2f,
                0.8f + accent.y * 0.2f,
                0.8f + accent.z * 0.2f,
                0.3f);
        }
        else
        {
            // Very subtle rainbow tint
            float hue = floatDist(rng);
            bubbleColor = ImVec4(
                0.9f + std::sin(hue * Mosaic::MathUtilities::Tau) * 0.1f,
                0.9f + std::sin(hue * Mosaic::MathUtilities::Tau + 2.09f) * 0.1f,
                0.9f + std::sin(hue * Mosaic::MathUtilities::Tau + 4.19f) * 0.1f,
                0.3f);
        }

        return ImGui::ColorConvertFloat4ToU32(bubbleColor);
    }

    bool BubblesBackground::isOutOfBounds(const Bubble& bubble, ImVec2 const& size)
    {
        // Remove bubbles that have floated too far off screen
        return bubble.position.y < -bubble.radius * 2.0f ||       // Too high
               bubble.position.x < -bubble.radius * 2.0f ||       // Too far left
               bubble.position.x > size.x + bubble.radius * 2.0f; // Too far right
    }

}
