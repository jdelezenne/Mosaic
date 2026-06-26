#include "StarfieldBackground.hpp"
#include "Mosaic/Core/MathUtilities.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/UI/ThemeManager.hpp"

#include <algorithm>

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(StarfieldBackgroundProvider)
    bool StarfieldBackground::initialize()
    {
        particles.removeAll();
        particles.reserve(particleCount);

        animationTime = 0.0f;
        lastUpdateTime = 0.0;

        return true;
    }

    void StarfieldBackground::finalize()
    {
        particles.removeAll();
    }

    void StarfieldBackground::update(ImVec2 const& desiredSize)
    {
        double const now = ImGui::GetTime();
        if (lastUpdateTime == 0.0)
        {
            lastUpdateTime = now;
        }
        float const deltaTime = static_cast<float>(now - lastUpdateTime);
        lastUpdateTime = now;
        animationTime += deltaTime;

        // Update center point
        centerPoint.x = desiredSize.x * 0.5f;
        centerPoint.y = desiredSize.y * 0.5f;

        // Load settings
        particleCount = ExtensionSettings::get<int>("starfield.amount");
        spawnRadius = ExtensionSettings::get<float>("starfield.radius");
        movementSpeed = ExtensionSettings::get<float>("starfield.speed");
        fogEnabled = ExtensionSettings::get<bool>("starfield.fog");
        direction = ExtensionSettings::get<String>("starfield.direction");

        // Regenerate particles if size changed or count changed
        if (particles.isEmpty() ||
            static_cast<int>(particles.getCount()) != particleCount ||
            std::abs(desiredSize.x - lastSize.x) > 10.0f ||
            std::abs(desiredSize.y - lastSize.y) > 10.0f)
        {
            generateParticles(desiredSize);
        }

        updateParticles(deltaTime, desiredSize);
        lastSize = desiredSize;
    }

    void StarfieldBackground::generateParticles(ImVec2 const& size)
    {
        particles.removeAll();
        particles.reserve(particleCount);

        // Generate random positions within a cube (like threejs example)
        std::uniform_real_distribution<float> posDist(-spawnRadius, spawnRadius);

        for (int i = 0; i < particleCount; ++i)
        {
            Particle particle;
            particle.x = posDist(rng);
            particle.y = posDist(rng);
            particle.z = posDist(rng);
            particle.brightness = 1.0f;
            particle.active = true;

            particles.append(particle);
        }
    }

    void StarfieldBackground::updateParticles(float deltaTime, ImVec2 const& size)
    {
        // Move stars in selected direction (forward or backward through space)
        float movementAmount = -movementSpeed * deltaTime;

        if (direction == "backward")
        {  // negative Z (stars approach camera)
            movementAmount = -movementAmount;
        }

        for (Particle& particle : particles)
        {
            // Move particle in Z direction (forward or backward)
            particle.z += movementAmount;

            // Apply modulo wrapping to create infinite tunnel effect
            // This replicates: transformed.xyz = mod(transformed.xyz, spawnRadius * 2.0) - spawnRadius
            wrapParticlePosition(particle);

            // Ensure particle isn't stuck near the projection singularity
            nudgeIfNearCenter(particle);

            // Calculate distance from center (0,0,0)
            float distanceFromCenter = std::sqrt(particle.x * particle.x +
                                                 particle.y * particle.y +
                                                 particle.z * particle.z);

            // Hide points outside sphere radius (like threejs: step(distance(...), spawnRadius))
            if (distanceFromCenter <= spawnRadius)
            {
                particle.brightness = calculateParticleBrightness(particle);
                particle.active = true;
            }
            else
            {
                particle.brightness = 0.0f;
                particle.active = false;
            }
        }
    }

    void StarfieldBackground::wrapParticlePosition(Particle& particle)
    {
        // Apply modulo wrapping exactly like threejs shader:
        // transformed.xyz = mod(transformed.xyz, spawnRadius * 2.0) - spawnRadius
        float diameter = spawnRadius * 2.0f;

        // Proper modulo wrapping for negative numbers
        auto wrapCoord = [diameter, this](float coord) -> float
        {
            float wrapped = std::fmod(coord + spawnRadius, diameter);
            if (wrapped < 0.0f)
                wrapped += diameter;
            return wrapped - spawnRadius;
        };

        particle.x = wrapCoord(particle.x);
        particle.y = wrapCoord(particle.y);
        particle.z = wrapCoord(particle.z);
    }

    void StarfieldBackground::nudgeIfNearCenter(Particle& particle)
    {
        // If the particle is extremely close to the camera origin after wrapping,
        // it can appear stationary due to minimal projected displacement.
        // Apply a tiny random offset to avoid zero-motion artifacts.
        float const epsilon = 0.0005f;
        float const minAbs = 0.002f;
        if (std::fabs(particle.x) < epsilon && std::fabs(particle.y) < epsilon)
        {
            std::uniform_real_distribution<float> offsetDist(-minAbs, minAbs);
            particle.x += offsetDist(rng);
            particle.y += offsetDist(rng);
        }

        // Also avoid being exactly at the camera plane for z
        if (std::fabs(particle.z) < epsilon)
        {
            particle.z = (direction == "backward" ? -1.0f : 1.0f) * minAbs;
        }
    }

    void StarfieldBackground::resetParticle(Particle& particle)
    {
        std::uniform_real_distribution<float> posDist(-spawnRadius, spawnRadius);

        particle.x = posDist(rng);
        particle.y = posDist(rng);
        particle.z = -spawnRadius;  // Start at back of the tunnel
        particle.brightness = 1.0f;
        particle.active = true;
    }

    ImVec2 StarfieldBackground::projectParticle(const Particle& particle, ImVec2 const& size) const
    {
        // 3D to 2D perspective projection
        // Camera is at origin (0,0,0) looking down positive Z axis
        // Stars with negative Z are behind camera, positive Z are in front

        float fov = 70.0f;  // Field of view in degrees (like threejs camera)
        float aspect = size.x / size.y;
        float fovRadians = fov * MathUtilities::DegToRad;

        // Perspective projection
        float zDistance = particle.z + 20.0f;  // Move camera back from origin
        if (zDistance <= 0.1f)
            zDistance = 0.1f;  // Prevent division by zero

        float focalLength = 1.0f / std::tan(fovRadians * 0.5f);
        float projectedX = (particle.x * focalLength) / (zDistance * aspect);
        float projectedY = (particle.y * focalLength) / zDistance;

        // Convert to screen coordinates
        float screenX = centerPoint.x + projectedX * centerPoint.x;
        float screenY = centerPoint.y + projectedY * centerPoint.y;

        return ImVec2(screenX, screenY);
    }

    float StarfieldBackground::calculateParticleSize(const Particle& particle) const
    {
        // Base size from threejs (size: 0.1)
        float baseSize = 0.1f;

        // Size scaling based on distance from camera
        // Closer stars (negative Z) should appear larger
        float zDistance = particle.z + 20.0f;  // Camera offset
        if (zDistance <= 0.1f)
            zDistance = 0.1f;

        // Scale size inversely with distance (closer = bigger)
        float scale = 20.0f / zDistance;

        return baseSize * scale * 10.0f;  // Scale up for visibility
    }

    float StarfieldBackground::calculateParticleBrightness(const Particle& particle) const
    {
        // Calculate distance from center point (0,0,0)
        float distance = std::sqrt(particle.x * particle.x +
                                   particle.y * particle.y +
                                   particle.z * particle.z);

        // Hide points outside sphere shape (like threejs shader step function)
        if (distance > spawnRadius)
            return 0.0f;

        if (!fogEnabled)
            return 1.0f;

        // Exponential fog like threejs (exp(-distance * factor))
        float fogFactor = std::exp(-distance * 0.03f);
        return std::max(0.0f, std::min(1.0f, fogFactor));
    }

    ImU32 StarfieldBackground::getParticleColor(float brightness) const
    {
        // Use accent color from theme settings
        ImVec4 accentColor = ThemeManager::get().getAccentColor();
        accentColor.w = brightness;  // Apply brightness to alpha
        return ImGui::ColorConvertFloat4ToU32(accentColor);
    }

    void StarfieldBackground::render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size)
    {
        for (const Particle& particle : particles)
        {
            if (!particle.active || particle.brightness <= 0.0f)
                continue;

            // Project 3D position to 2D screen coordinates
            ImVec2 screenPos = projectParticle(particle, size);

            // Skip particles outside visible area (with larger padding for perspective)
            if (screenPos.x < -100.0f || screenPos.x > size.x + 100.0f ||
                screenPos.y < -100.0f || screenPos.y > size.y + 100.0f)
                continue;

            float particleSize = calculateParticleSize(particle);
            ImU32 particleColor = getParticleColor(particle.brightness);

            // Render particle as point (like threejs Points material)
            ImVec2 worldPos(origin.x + screenPos.x, origin.y + screenPos.y);

            if (particleSize < 0.5f)
            {
                // Very small distant particles - single pixel point
                drawList->AddRectFilled(worldPos, ImVec2(worldPos.x + 1, worldPos.y + 1), particleColor);
            }
            else if (particleSize < 2.0f)
            {
                // Small particles - small circle
                drawList->AddCircleFilled(worldPos, particleSize, particleColor, 4);
            }
            else
            {
                // Large close particles - bright circle with glow effect
                drawList->AddCircleFilled(worldPos, particleSize, particleColor, 8);

                // Add glow effect for very large particles
                if (particleSize > 3.0f)
                {
                    ImVec4 glowColor = ImGui::ColorConvertU32ToFloat4(particleColor);
                    glowColor.w *= 0.3f;  // Lower alpha for glow
                    ImU32 glow = ImGui::ColorConvertFloat4ToU32(glowColor);
                    drawList->AddCircleFilled(worldPos, particleSize * 1.5f, glow, 12);
                }
            }
        }
    }
}
