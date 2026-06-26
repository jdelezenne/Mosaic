#include "FireworksBackground.hpp"
#include "AmbientVisualService.hpp"

#include "Mosaic/Core/MathUtilities.hpp"
#include "Mosaic/UI/ThemeManager.hpp"

#include <algorithm>

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(FireworksBackgroundProvider)
    bool FireworksBackground::initialize()
    {
        // Initialize random number generator
        std::random_device rd;
        rng.seed(rd());

        fireworks.removeAll();
        lastTime = ImGui::GetTime();
        launchTimer = 0.0f;

        return true;
    }

    void FireworksBackground::finalize()
    {
        fireworks.removeAll();
    }

    void FireworksBackground::update(ImVec2 const& desiredSize)
    {
        currentSize = desiredSize;

        float currentTime = ImGui::GetTime();
        float deltaTime = currentTime - lastTime;
        lastTime = currentTime;

        // Clamp delta time to prevent huge jumps
        deltaTime = std::min(deltaTime, 1.0f / 30.0f);

        // Launch new fireworks
        launchTimer += deltaTime;
        if (launchTimer >= 1.0f / settings.launchRate && fireworks.getCount() < 10) // Limit active fireworks
        {
            launchFirework();
            launchTimer = 0.0f;
        }

        // Update all fireworks
        for (auto& firework : fireworks)
        {
            updateFirework(firework, deltaTime);
        }

        // Remove dead fireworks
        fireworks.removeRange(
            std::remove_if(fireworks.begin(), fireworks.end(), [](const Firework& fw)
                           {
                               return fw.isDead;
                           }),
            fireworks.end());
    }

    void FireworksBackground::render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size)
    {
        for (const auto& firework : fireworks)
        {
            renderFirework(drawList, firework, origin);
        }
    }

    void FireworksBackground::launchFirework()
    {
        if (currentSize.x <= 0 || currentSize.y <= 0)
            return;

        Firework firework;

        // Random launch position along bottom
        firework.launchPos.x = floatDist(rng) * currentSize.x;
        firework.launchPos.y = currentSize.y;
        firework.currentPos = firework.launchPos;

        // Random target position in upper 70% of screen
        firework.targetPos.x = floatDist(rng) * currentSize.x;
        firework.targetPos.y = floatDist(rng) * currentSize.y * 0.7f + currentSize.y * 0.1f;

        // Flight time and velocity calculation
        firework.maxFlightTime = settings.minFlightTime + floatDist(rng) * (settings.maxFlightTime - settings.minFlightTime);
        ImVec2 displacement = ImVec2(
            firework.targetPos.x - firework.launchPos.x,
            firework.targetPos.y - firework.launchPos.y);

        firework.velocity.x = displacement.x / firework.maxFlightTime;
        firework.velocity.y = displacement.y / firework.maxFlightTime - 0.5f * settings.gravity * firework.maxFlightTime;

        firework.flightTime = 0.0f;
        firework.type = getRandomFireworkType();
        firework.primaryColor = getRandomColor();
        firework.secondaryColor = getRandomColor();
        firework.hasExploded = false;
        firework.isDead = false;

        fireworks.append(firework);
    }

    void FireworksBackground::updateFirework(Firework& firework, float deltaTime)
    {
        if (!firework.hasExploded)
        {
            // Update flight
            firework.flightTime += deltaTime;

            // Apply gravity during flight
            firework.velocity.y += settings.gravity * deltaTime;

            // Update position
            firework.currentPos.x += firework.velocity.x * deltaTime;
            firework.currentPos.y += firework.velocity.y * deltaTime;

            // Check if should explode
            if (firework.flightTime >= firework.maxFlightTime ||
                firework.currentPos.y <= firework.targetPos.y)
            {
                explodeFirework(firework);
            }
        }
        else
        {
            // Update explosion particles
            bool hasLiveParticles = false;

            for (auto& particle : firework.particles)
            {
                updateParticle(particle, deltaTime);
                if (particle.life > 0.0f)
                {
                    hasLiveParticles = true;
                }
            }

            // Remove dead particles
            firework.particles.removeRange(
                std::remove_if(firework.particles.begin(), firework.particles.end(), [](const Particle& p)
                               {
                                   return p.life <= 0.0f;
                               }),
                firework.particles.end());

            if (!hasLiveParticles)
            {
                firework.isDead = true;
            }
        }
    }

    void FireworksBackground::explodeFirework(Firework& firework)
    {
        firework.hasExploded = true;
        firework.currentPos = firework.targetPos; // Snap to exact target
        createExplosionParticles(firework);
    }

    void FireworksBackground::createExplosionParticles(Firework& firework)
    {
        int particleCount = static_cast<int>(settings.particleCount);
        firework.particles.removeAll();
        firework.particles.reserve(particleCount);

        for (int i = 0; i < particleCount; ++i)
        {
            Particle particle;
            particle.position = firework.currentPos;

            // Get pattern-based direction
            ImVec2 direction = getFireworkPattern(firework.type, 0.0f, i, particleCount);

            // Apply explosion speed with some randomization
            float speed = settings.explosionSpeed * (0.5f + floatDist(rng) * 0.5f);
            particle.velocity = ImVec2(direction.x * speed, direction.y * speed);

            particle.acceleration = ImVec2(0.0f, settings.gravity);

            // Choose color (mix of primary and secondary)
            particle.color = (floatDist(rng) < 0.7f) ? firework.primaryColor : firework.secondaryColor;

            particle.life = 1.0f;
            particle.maxLife = settings.particleLife * (0.8f + floatDist(rng) * 0.4f); // Vary lifetime
            particle.size = 2.0f + floatDist(rng) * 3.0f;
            particle.brightness = 1.0f;
            particle.twinkle = floatDist(rng) * Mosaic::MathUtilities::Tau; // Random phase
            particle.isSparkle = false;

            firework.particles.append(particle);
        }
    }

    void FireworksBackground::updateParticle(Particle& particle, float deltaTime)
    {
        // Update physics
        particle.velocity.x += particle.acceleration.x * deltaTime;
        particle.velocity.y += particle.acceleration.y * deltaTime;

        // Apply air resistance
        particle.velocity.x *= settings.airResistance;
        particle.velocity.y *= settings.airResistance;

        // Update position
        particle.position.x += particle.velocity.x * deltaTime;
        particle.position.y += particle.velocity.y * deltaTime;

        // Update life
        particle.life -= deltaTime / particle.maxLife;
        particle.life = std::max(0.0f, particle.life);

        // Update twinkling
        particle.twinkle += deltaTime * 5.0f;
        particle.brightness = 0.7f + 0.3f * std::sin(particle.twinkle);

        // Create trailing sparkles occasionally
        if (particle.life > 0.5f && floatDist(rng) < settings.sparkleChance * deltaTime)
        {
            createSparkleTrail(particle);
        }
    }

    void FireworksBackground::renderFirework(ImDrawList* drawList, const Firework& firework, ImVec2 const& origin)
    {
        if (!firework.hasExploded)
        {
            // Render flying firework as a bright dot with small trail
            ImVec2 screenPos = ImVec2(origin.x + firework.currentPos.x, origin.y + firework.currentPos.y);

            // Trail effect
            ImVec2 trailStart = ImVec2(
                screenPos.x - firework.velocity.x * 0.05f,
                screenPos.y - firework.velocity.y * 0.05f);

            drawList->AddLine(trailStart, screenPos, firework.primaryColor, 2.0f);
            drawList->AddCircleFilled(screenPos, 3.0f, firework.primaryColor);
        }
        else
        {
            // Render explosion particles
            for (const auto& particle : firework.particles)
            {
                renderParticle(drawList, particle, origin);
            }
        }
    }

    void FireworksBackground::renderParticle(ImDrawList* drawList, const Particle& particle, ImVec2 const& origin)
    {
        if (particle.life <= 0.0f)
            return;

        ImVec2 screenPos = ImVec2(origin.x + particle.position.x, origin.y + particle.position.y);

        // Calculate alpha based on life and brightness
        float alpha = particle.life * particle.brightness;

        ImVec4 color = ImGui::ColorConvertU32ToFloat4(particle.color);
        color.w = alpha;
        ImU32 finalColor = ImGui::ColorConvertFloat4ToU32(color);

        // Render as circle with size based on life (starts big, shrinks)
        float size = particle.size * (0.3f + 0.7f * particle.life);
        drawList->AddCircleFilled(screenPos, size, finalColor);

        // Add bloom effect for brighter particles
        if (particle.brightness > 0.8f)
        {
            ImVec4 bloomColor = color;
            bloomColor.w *= 0.3f;
            drawList->AddCircleFilled(screenPos, size * 2.0f, ImGui::ColorConvertFloat4ToU32(bloomColor));
        }
    }

    FireworkType FireworksBackground::getRandomFireworkType()
    {
        int typeCount = static_cast<int>(FireworkType::Fountain) + 1;
        return static_cast<FireworkType>(static_cast<int>(floatDist(rng) * typeCount));
    }

    ImU32 FireworksBackground::getRandomColor()
    {
        // Mix of vibrant firework colors and theme accent
        float colorChoice = floatDist(rng);

        if (colorChoice < 0.15f)
        {
            return getThemeAccentColor(); // Theme integration
        }
        else if (colorChoice < 0.3f)
        {
            return IM_COL32(255, 100, 100, 255); // Red
        }
        else if (colorChoice < 0.45f)
        {
            return IM_COL32(100, 255, 100, 255); // Green
        }
        else if (colorChoice < 0.6f)
        {
            return IM_COL32(100, 100, 255, 255); // Blue
        }
        else if (colorChoice < 0.75f)
        {
            return IM_COL32(255, 255, 100, 255); // Yellow
        }
        else if (colorChoice < 0.9f)
        {
            return IM_COL32(255, 100, 255, 255); // Magenta
        }
        else
        {
            return IM_COL32(100, 255, 255, 255); // Cyan
        }
    }

    ImU32 FireworksBackground::getThemeAccentColor()
    {
        ImVec4 accent = ThemeManager::get().getAccentColor();
        return ImGui::ColorConvertFloat4ToU32(accent);
    }

    ImVec2 FireworksBackground::getFireworkPattern(FireworkType type, float angle, int particleIndex, int totalParticles)
    {
        float baseAngle = (static_cast<float>(particleIndex) / static_cast<float>(totalParticles)) * Mosaic::MathUtilities::Tau;

        switch (type)
        {
            case FireworkType::Circular:
            {
                return ImVec2(std::cos(baseAngle), std::sin(baseAngle));
            }

            case FireworkType::Star:
            {
                // Create 5-pointed star pattern
                int starPoints = 5;
                float starAngle = baseAngle * starPoints;
                float radius = (particleIndex % 2 == 0) ? 1.0f : 0.6f; // Alternate radius for star effect
                return ImVec2(std::cos(starAngle) * radius, std::sin(starAngle) * radius);
            }

            case FireworkType::Heart:
            {
                // Heart shape using parametric equations
                float t = baseAngle;
                float x = 16.0f * std::pow(std::sin(t), 3);
                float y = 13.0f * std::cos(t) - 5.0f * std::cos(2 * t) - 2.0f * std::cos(3 * t) - std::cos(4 * t);
                float magnitude = std::sqrt(x * x + y * y);
                if (magnitude > 0)
                {
                    x /= magnitude;
                    y /= magnitude;
                }
                return ImVec2(x, -y); // Flip Y for upright heart
            }

            case FireworkType::Willow:
            {
                // Drooping willow effect - particles start outward then curve down
                float outward = 0.3f + 0.7f * floatDist(rng);
                return ImVec2(
                    std::cos(baseAngle) * outward,
                    std::sin(baseAngle) * outward - 0.5f // Bias downward
                );
            }

            case FireworkType::Chrysanthemum:
            {
                // Dense, flower-like burst with many small clusters
                float clusterAngle = baseAngle + (floatDist(rng) - 0.5f) * 0.5f; // Add some spread
                float radius = 0.8f + floatDist(rng) * 0.4f;                     // Vary radius
                return ImVec2(std::cos(clusterAngle) * radius, std::sin(clusterAngle) * radius);
            }

            case FireworkType::Ring:
            {
                // Ring/donut shape - particles only go outward in ring
                if (particleIndex < totalParticles * 0.3f || particleIndex > totalParticles * 0.7f)
                {
                    return ImVec2(0, 0); // No particles in center
                }
                return ImVec2(std::cos(baseAngle), std::sin(baseAngle));
            }

            case FireworkType::Fountain:
            {
                // Fountain spray upward and outward
                float spreadAngle = baseAngle * 0.5f - 1.57f; // Focus upward
                return ImVec2(std::cos(spreadAngle) * 0.8f, std::sin(spreadAngle));
            }
        }

        // Default circular
        return ImVec2(std::cos(baseAngle), std::sin(baseAngle));
    }

    void FireworksBackground::createSparkleTrail(const Particle& particle)
    {
        // This could add trailing sparkle particles, but for now we'll keep it simple
        // The twinkling brightness effect provides the sparkle
    }
}
