#include "FallingLeavesBackground.hpp"
#include "Mosaic/Core/MathUtilities.hpp"

#include <algorithm>

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(FallingLeavesBackgroundProvider)
    bool FallingLeavesBackground::initialize()
    {
        // Initialize random number generator
        std::random_device rd;
        rng.seed(rd());

        leaves.removeAll();
        leaves.reserve(settings.maxLeaves);

        lastTime = ImGui::GetTime();
        spawnTimer = 0.0f;
        windPhase = 0.0f;

        // Spawn some initial leaves for immediate visibility
        currentSize = ImVec2(800, 600);  // Temporary size for initial spawn
        for (int i = 0; i < 5; ++i)
        {
            spawnLeaf();
            // Place initial leaves at various heights for immediate visibility
            if (!leaves.isEmpty())
            {
                auto& leaf = leaves.back();
                leaf.position.y = floatDist(rng) * currentSize.y * 0.5f;  // Spread them in upper half
                leaf.age = floatDist(rng) * 10.0f;                        // Give them random ages so they're already visible
                leaf.life = 1.0f;                                         // Start at full visibility for initial leaves
            }
        }

        return true;
    }

    void FallingLeavesBackground::finalize()
    {
        leaves.removeAll();
    }

    void FallingLeavesBackground::update(ImVec2 const& desiredSize)
    {
        currentSize = desiredSize;

        float currentTime = ImGui::GetTime();
        float deltaTime = currentTime - lastTime;
        lastTime = currentTime;

        // Clamp delta time to prevent huge jumps
        deltaTime = std::min(deltaTime, 1.0f / 30.0f);

        // Update global wind
        windPhase += deltaTime * 0.5f;

        // Update spawn timer
        spawnTimer += deltaTime;

        // Spawn new leaves
        if (leaves.getCount() < static_cast<size_t>(settings.maxLeaves) && spawnTimer >= 1.0f / settings.spawnRate)
        {
            spawnLeaf();
            spawnTimer = 0.0f;
        }

        // Update existing leaves
        for (auto& leaf : leaves)
        {
            updateLeaf(leaf, deltaTime);
        }

        // Remove leaves that have fallen off screen or died
        leaves.removeRange(
            std::remove_if(leaves.begin(), leaves.end(), [this](const Leaf& leaf)
                           {
                               return leaf.age > 45.0f ||  // Died of old age
                                      isOutOfBounds(leaf, ImVec2(0, 0), currentSize);
                           }),
            leaves.end());
    }

    void FallingLeavesBackground::render(ImDrawList* drawList, ImVec2 const& origin, [[maybe_unused]] ImVec2 const& size)
    {
        for (const auto& leaf : leaves)
        {
            // Create a copy with offset position for drawing
            Leaf offsetLeaf = leaf;
            offsetLeaf.position.x += origin.x;
            offsetLeaf.position.y += origin.y;
            drawLeaf(drawList, offsetLeaf);
        }
    }

    void FallingLeavesBackground::spawnLeaf()
    {
        if (leaves.getCount() >= static_cast<size_t>(settings.maxLeaves))
        {
            return;
        }

        Leaf leaf;

        // Random position at top of screen (slightly above)
        leaf.position.x = floatDist(rng) * (currentSize.x + 100.0f) - 50.0f;  // Can spawn off edges
        leaf.position.y = -10.0f - floatDist(rng) * 10.0f;                    // Start just above screen (reduced distance)

        // Random size and type
        leaf.size = settings.minSize + floatDist(rng) * (settings.maxSize - settings.minSize);
        leaf.type = getRandomLeafType();

        // Physics properties
        leaf.mass = 0.5f + floatDist(rng) * 0.8f;           // Varies fall speed
        leaf.velocity.x = (floatDist(rng) - 0.5f) * 10.0f;  // Random horizontal drift
        leaf.velocity.y = 5.0f + floatDist(rng) * 10.0f;    // Initial downward speed

        // Rotation
        leaf.rotation = floatDist(rng) * Mosaic::MathUtilities::Tau;                       // Random starting angle
        leaf.rotationSpeed = (floatDist(rng) - 0.5f) * settings.rotationVariation * 2.0f;  // Can spin either way

        // Animation phases
        leaf.swayPhase = floatDist(rng) * Mosaic::MathUtilities::Tau;
        leaf.flutterPhase = 0.0f;
        leaf.falling = true;
        leaf.life = 0.0f;  // Start invisible for fade-in
        leaf.age = 0.0f;   // Just born

        // Color
        leaf.color = generateLeafColor(leaf.type);

        leaves.append(leaf);
    }

    void FallingLeavesBackground::updateLeaf(Leaf& leaf, float deltaTime)
    {
        // Update age and life phases
        leaf.age += deltaTime;

        const float fadeInTime = 0.5f;   // Fade in over 0.5 seconds
        const float lifeTime = 45.0f;    // Live for 45 seconds total
        const float fadeOutTime = 2.0f;  // Fade out over last 2 seconds

        if (leaf.age < fadeInTime)
        {
            // Fade in phase
            leaf.life = leaf.age / fadeInTime;
        }
        else if (leaf.age < lifeTime - fadeOutTime)
        {
            // Full life phase
            leaf.life = 1.0f;
        }
        else if (leaf.age < lifeTime)
        {
            // Fade out phase
            float fadeProgress = (leaf.age - (lifeTime - fadeOutTime)) / fadeOutTime;
            leaf.life = 1.0f - fadeProgress;
        }
        else
        {
            // Dead
            leaf.life = 0.0f;
        }

        // Random chance to start fluttering (brief upward movement)
        if (leaf.falling && floatDist(rng) < settings.flutterProbability)
        {
            leaf.falling = false;
            leaf.flutterPhase = 0.0f;
            leaf.velocity.y = -15.0f - floatDist(rng) * 10.0f;  // Flutter upward
        }

        // Handle flutter state
        if (!leaf.falling)
        {
            leaf.flutterPhase += deltaTime * 2.0f;
            if (leaf.flutterPhase >= 1.0f)
            {
                leaf.falling = true;  // Return to falling
            }
        }

        // Physics simulation

        // Gravity (varies by mass)
        float gravityForce = settings.gravity * leaf.mass;
        leaf.velocity.y += gravityForce * deltaTime;

        // Wind effect (global + individual sway)
        float globalWind = std::sin(windPhase) * settings.windStrength * settings.windVariation;
        leaf.swayPhase += deltaTime * (1.0f + floatDist(rng) * 0.5f);
        float individualSway = std::sin(leaf.swayPhase) * settings.swayStrength;

        leaf.velocity.x += (globalWind + individualSway) * deltaTime;

        // Air resistance (more for larger leaves)
        float drag = settings.airResistance * leaf.size * 0.1f;
        leaf.velocity.x *= (1.0f - drag * deltaTime);
        leaf.velocity.y *= (1.0f - drag * deltaTime * 0.5f);  // Less vertical drag

        // Update position
        leaf.position.x += leaf.velocity.x * deltaTime;
        leaf.position.y += leaf.velocity.y * deltaTime;

        // Update rotation
        leaf.rotation += leaf.rotationSpeed * deltaTime;

        // Adjust rotation speed based on fall speed (faster fall = faster spin)
        float speedFactor = std::abs(leaf.velocity.y) * 0.1f;
        leaf.rotationSpeed += (floatDist(rng) - 0.5f) * speedFactor * deltaTime;

        // Keep rotation speed reasonable
        leaf.rotationSpeed = std::clamp(leaf.rotationSpeed, -4.0f, 4.0f);

        // Life/age management is now handled at the beginning of updateLeaf()
    }

    void FallingLeavesBackground::drawLeaf(ImDrawList* drawList, const Leaf& leaf)
    {
        // Apply life-based alpha (more opaque for better visibility)
        float alpha = leaf.life * 0.9f;

        ImVec4 leafColor = ImGui::ColorConvertU32ToFloat4(leaf.color);
        leafColor.w = alpha;
        ImU32 finalColor = ImGui::ColorConvertFloat4ToU32(leafColor);

        // Draw the appropriate leaf type
        switch (leaf.type)
        {
            case LeafType::Maple:
                drawMapleLeaf(drawList, leaf.position, leaf.size, finalColor, leaf.rotation);
                break;
            case LeafType::Oak:
                drawOakLeaf(drawList, leaf.position, leaf.size, finalColor, leaf.rotation);
                break;
            case LeafType::Birch:
                drawBirchLeaf(drawList, leaf.position, leaf.size, finalColor, leaf.rotation);
                break;
            case LeafType::Willow:
                drawWillowLeaf(drawList, leaf.position, leaf.size, finalColor, leaf.rotation);
                break;
        }
    }

    void FallingLeavesBackground::drawMapleLeaf(ImDrawList* drawList, ImVec2 center, float size, ImU32 color, float rotation)
    {
        // Classic 5-pointed maple leaf shape
        Vector<ImVec2> points = {
            ImVec2(0.0f, -1.0f),   // Top point
            ImVec2(0.3f, -0.3f),   // Upper right
            ImVec2(0.8f, -0.2f),   // Right point
            ImVec2(0.4f, 0.1f),    // Lower right
            ImVec2(0.2f, 0.8f),    // Bottom right
            ImVec2(0.0f, 0.5f),    // Bottom center
            ImVec2(-0.2f, 0.8f),   // Bottom left
            ImVec2(-0.4f, 0.1f),   // Lower left
            ImVec2(-0.8f, -0.2f),  // Left point
            ImVec2(-0.3f, -0.3f)   // Upper left
        };

        // Transform and rotate points
        for (auto& point : points)
        {
            point.x *= size;
            point.y *= size;
            point = rotatePoint(point, ImVec2(0, 0), rotation);
            point.x += center.x;
            point.y += center.y;
        }

        drawList->AddConvexPolyFilled(points.asPointer(), static_cast<int>(points.getCount()), color);

        // Add stem
        ImVec2 stemStart = rotatePoint(ImVec2(0, size * 0.5f), ImVec2(0, 0), rotation);
        ImVec2 stemEnd = rotatePoint(ImVec2(0, size * 0.8f), ImVec2(0, 0), rotation);
        drawList->AddLine(
            ImVec2(center.x + stemStart.x, center.y + stemStart.y),
            ImVec2(center.x + stemEnd.x, center.y + stemEnd.y),
            color,
            2.0f);
    }

    void FallingLeavesBackground::drawOakLeaf(ImDrawList* drawList, ImVec2 center, float size, ImU32 color, float rotation)
    {
        // Oak leaf with rounded lobes
        Vector<ImVec2> points = {
            ImVec2(0.0f, -1.0f),   // Tip
            ImVec2(0.4f, -0.6f),   // Right upper lobe
            ImVec2(0.6f, -0.2f),   // Right middle lobe
            ImVec2(0.5f, 0.2f),    // Right lower lobe
            ImVec2(0.2f, 0.7f),    // Bottom right
            ImVec2(0.0f, 0.6f),    // Bottom center
            ImVec2(-0.2f, 0.7f),   // Bottom left
            ImVec2(-0.5f, 0.2f),   // Left lower lobe
            ImVec2(-0.6f, -0.2f),  // Left middle lobe
            ImVec2(-0.4f, -0.6f)   // Left upper lobe
        };

        // Transform and rotate points
        for (auto& point : points)
        {
            point.x *= size;
            point.y *= size;
            point = rotatePoint(point, ImVec2(0, 0), rotation);
            point.x += center.x;
            point.y += center.y;
        }

        drawList->AddConvexPolyFilled(points.asPointer(), static_cast<int>(points.getCount()), color);

        // Add stem
        ImVec2 stemStart = rotatePoint(ImVec2(0, size * 0.6f), ImVec2(0, 0), rotation);
        ImVec2 stemEnd = rotatePoint(ImVec2(0, size * 0.9f), ImVec2(0, 0), rotation);
        drawList->AddLine(
            ImVec2(center.x + stemStart.x, center.y + stemStart.y),
            ImVec2(center.x + stemEnd.x, center.y + stemEnd.y),
            color,
            1.5f);
    }

    void FallingLeavesBackground::drawBirchLeaf(ImDrawList* drawList, ImVec2 center, float size, ImU32 color, float rotation)
    {
        // Simple oval/teardrop shape
        Vector<ImVec2> points = {
            ImVec2(0.0f, -1.0f),   // Pointed tip
            ImVec2(0.4f, -0.7f),   // Right upper
            ImVec2(0.6f, -0.2f),   // Right widest
            ImVec2(0.5f, 0.3f),    // Right lower
            ImVec2(0.2f, 0.7f),    // Bottom right
            ImVec2(0.0f, 0.6f),    // Bottom center
            ImVec2(-0.2f, 0.7f),   // Bottom left
            ImVec2(-0.5f, 0.3f),   // Left lower
            ImVec2(-0.6f, -0.2f),  // Left widest
            ImVec2(-0.4f, -0.7f)   // Left upper
        };

        // Transform and rotate points
        for (auto& point : points)
        {
            point.x *= size;
            point.y *= size;
            point = rotatePoint(point, ImVec2(0, 0), rotation);
            point.x += center.x;
            point.y += center.y;
        }

        drawList->AddConvexPolyFilled(points.asPointer(), static_cast<int>(points.getCount()), color);

        // Add stem
        ImVec2 stemStart = rotatePoint(ImVec2(0, size * 0.6f), ImVec2(0, 0), rotation);
        ImVec2 stemEnd = rotatePoint(ImVec2(0, size * 0.8f), ImVec2(0, 0), rotation);
        drawList->AddLine(
            ImVec2(center.x + stemStart.x, center.y + stemStart.y),
            ImVec2(center.x + stemEnd.x, center.y + stemEnd.y),
            color,
            1.0f);
    }

    void FallingLeavesBackground::drawWillowLeaf(ImDrawList* drawList, ImVec2 center, float size, ImU32 color, float rotation)
    {
        // Long, narrow leaf
        Vector<ImVec2> points = {
            ImVec2(0.0f, -1.2f),    // Pointed tip (longer than others)
            ImVec2(0.2f, -0.8f),    // Right upper
            ImVec2(0.25f, -0.2f),   // Right widest (narrow)
            ImVec2(0.2f, 0.4f),     // Right lower
            ImVec2(0.1f, 0.8f),     // Bottom right
            ImVec2(0.0f, 0.7f),     // Bottom center
            ImVec2(-0.1f, 0.8f),    // Bottom left
            ImVec2(-0.2f, 0.4f),    // Left lower
            ImVec2(-0.25f, -0.2f),  // Left widest
            ImVec2(-0.2f, -0.8f)    // Left upper
        };

        // Transform and rotate points
        for (auto& point : points)
        {
            point.x *= size;
            point.y *= size;
            point = rotatePoint(point, ImVec2(0, 0), rotation);
            point.x += center.x;
            point.y += center.y;
        }

        drawList->AddConvexPolyFilled(points.asPointer(), static_cast<int>(points.getCount()), color);

        // Add stem
        ImVec2 stemStart = rotatePoint(ImVec2(0, size * 0.7f), ImVec2(0, 0), rotation);
        ImVec2 stemEnd = rotatePoint(ImVec2(0, size * 0.9f), ImVec2(0, 0), rotation);
        drawList->AddLine(
            ImVec2(center.x + stemStart.x, center.y + stemStart.y),
            ImVec2(center.x + stemEnd.x, center.y + stemEnd.y),
            color,
            1.0f);
    }

    ImU32 FallingLeavesBackground::generateLeafColor(LeafType type)
    {
        // Generate autumn colors based on leaf type
        ImVec4 color;

        float variation = floatDist(rng);

        switch (type)
        {
            case LeafType::Maple:
                if (variation < 0.4f)
                    color = ImVec4(0.8f, 0.2f, 0.1f, 1.0f);  // Deep red
                else if (variation < 0.7f)
                    color = ImVec4(1.0f, 0.4f, 0.1f, 1.0f);  // Orange
                else
                    color = ImVec4(0.9f, 0.7f, 0.2f, 1.0f);  // Golden yellow
                break;

            case LeafType::Oak:
                if (variation < 0.5f)
                    color = ImVec4(0.6f, 0.3f, 0.1f, 1.0f);  // Brown
                else
                    color = ImVec4(0.8f, 0.5f, 0.2f, 1.0f);  // Light brown/tan
                break;

            case LeafType::Birch:
                color = ImVec4(0.9f, 0.8f, 0.3f, 1.0f);  // Bright yellow
                break;

            case LeafType::Willow:
                if (variation < 0.6f)
                    color = ImVec4(0.7f, 0.8f, 0.3f, 1.0f);  // Yellow-green
                else
                    color = ImVec4(0.9f, 0.9f, 0.4f, 1.0f);  // Pale yellow
                break;
        }

        // Add slight random variation
        color.x += (floatDist(rng) - 0.5f) * 0.1f;
        color.y += (floatDist(rng) - 0.5f) * 0.1f;
        color.z += (floatDist(rng) - 0.5f) * 0.1f;

        // Clamp values
        color.x = std::clamp(color.x, 0.0f, 1.0f);
        color.y = std::clamp(color.y, 0.0f, 1.0f);
        color.z = std::clamp(color.z, 0.0f, 1.0f);

        return ImGui::ColorConvertFloat4ToU32(color);
    }

    LeafType FallingLeavesBackground::getRandomLeafType()
    {
        float choice = floatDist(rng);

        if (choice < 0.3f)
            return LeafType::Maple;
        else if (choice < 0.5f)
            return LeafType::Oak;
        else if (choice < 0.8f)
            return LeafType::Birch;
        else
            return LeafType::Willow;
    }

    bool FallingLeavesBackground::isOutOfBounds(const Leaf& leaf, ImVec2 const& origin, ImVec2 const& size)
    {
        // Remove leaves that have fallen too far off screen
        return leaf.position.y > size.y + leaf.size * 2.0f ||  // Fallen below
               leaf.position.x < -leaf.size * 3.0f ||          // Too far left
               leaf.position.x > size.x + leaf.size * 3.0f;    // Too far right
    }

    ImVec2 FallingLeavesBackground::rotatePoint(ImVec2 point, ImVec2 center, float angle)
    {
        float cos_a = std::cos(angle);
        float sin_a = std::sin(angle);

        ImVec2 translated = ImVec2(point.x - center.x, point.y - center.y);

        return ImVec2(
            translated.x * cos_a - translated.y * sin_a + center.x,
            translated.x * sin_a + translated.y * cos_a + center.y);
    }
}
