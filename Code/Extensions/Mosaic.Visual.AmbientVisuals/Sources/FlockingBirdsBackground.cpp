#include "FlockingBirdsBackground.hpp"

#include "Mosaic/Core/MathUtilities.hpp"
#include "Mosaic/UI/ThemeManager.hpp"

#include <algorithm>

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(FlockingBirdsBackgroundProvider)
    bool FlockingBirdsBackground::initialize()
    {
        // Initialize random number generator
        std::random_device rd;
        rng.seed(rd());

        flock.removeAll();
        flock.reserve(settings.maxBirds);

        lastTime = ImGui::GetTime();
        spawnTimer = 0.0f;

        return true;
    }

    void FlockingBirdsBackground::finalize()
    {
        flock.removeAll();
    }

    void FlockingBirdsBackground::update(ImVec2 const& desiredSize)
    {
        currentSize = desiredSize;

        float currentTime = ImGui::GetTime();
        float deltaTime = currentTime - lastTime;
        lastTime = currentTime;

        // Clamp delta time to prevent huge jumps
        deltaTime = std::min(deltaTime, 1.0f / 30.0f);

        // Update spawn timer
        spawnTimer += deltaTime;

        // Spawn new birds occasionally
        if (flock.getCount() < static_cast<size_t>(settings.maxBirds) && spawnTimer >= 1.0f / settings.spawnRate)
        {
            spawnBird();
            spawnTimer = 0.0f;
        }

        // Update existing birds
        for (auto& bird : flock)
        {
            updateBird(bird, deltaTime);
        }

        // Remove birds that have flown too far off screen
        flock.removeRange(
            std::remove_if(flock.begin(), flock.end(), [this](const Bird& bird)
                           {
                               return isOutOfBounds(bird, ImVec2(0, 0), currentSize);
                           }),
            flock.end());
    }

    void FlockingBirdsBackground::render(ImDrawList* drawList, ImVec2 const& origin, [[maybe_unused]] ImVec2 const& size)
    {
        for (const auto& bird : flock)
        {
            // Create a copy with offset position for drawing
            Bird offsetBird = bird;
            offsetBird.position.x += origin.x;
            offsetBird.position.y += origin.y;
            drawBird(drawList, offsetBird);
        }
    }

    void FlockingBirdsBackground::spawnBird()
    {
        if (flock.getCount() >= static_cast<size_t>(settings.maxBirds))
        {
            return;
        }

        Bird bird;

        // Random edge spawn position
        int edge = rng() % 4;  // 0=top, 1=right, 2=bottom, 3=left

        switch (edge)
        {
            case 0:  // Top
                bird.position.x = floatDist(rng) * currentSize.x;
                bird.position.y = -20.0f;
                bird.velocity = ImVec2(0.0f, 1.0f);  // Start moving down
                break;
            case 1:  // Right
                bird.position.x = currentSize.x + 20.0f;
                bird.position.y = floatDist(rng) * currentSize.y;
                bird.velocity = ImVec2(-1.0f, 0.0f);  // Start moving left
                break;
            case 2:  // Bottom
                bird.position.x = floatDist(rng) * currentSize.x;
                bird.position.y = currentSize.y + 20.0f;
                bird.velocity = ImVec2(0.0f, -1.0f);  // Start moving up
                break;
            case 3:  // Left
                bird.position.x = -20.0f;
                bird.position.y = floatDist(rng) * currentSize.y;
                bird.velocity = ImVec2(1.0f, 0.0f);  // Start moving right
                break;
        }

        // Add some randomness to initial velocity
        bird.velocity.x += (floatDist(rng) - 0.5f) * 0.5f;
        bird.velocity.y += (floatDist(rng) - 0.5f) * 0.5f;
        bird.velocity = normalize(bird.velocity);

        // Random properties
        bird.size = settings.minSize + floatDist(rng) * (settings.maxSize - settings.minSize);
        bird.maxSpeed = settings.maxSpeed * (0.8f + floatDist(rng) * 0.4f);  // Individual speed variation
        bird.wingPhase = floatDist(rng) * Mosaic::MathUtilities::Tau;        // Random wing phase
        bird.life = 1.0f;                                                    // Start fully visible for debugging

        // Solo bird behavior
        bird.isSolo = floatDist(rng) < settings.soloProbability;
        if (bird.isSolo)
        {
            bird.soloTimer = settings.soloMinDuration +
                             floatDist(rng) * (settings.soloMaxDuration - settings.soloMinDuration);
        }
        else
        {
            bird.soloTimer = 0.0f;
        }

        bird.color = generateBirdColor();

        flock.append(bird);
    }

    void FlockingBirdsBackground::updateBird(Bird& bird, float deltaTime)
    {
        // Fade in new birds
        if (bird.life < 1.0f)
        {
            bird.life += deltaTime * 2.0f;  // Fade in over 0.5 seconds
            bird.life = std::min(bird.life, 1.0f);
        }

        // Update solo timer
        if (bird.isSolo)
        {
            bird.soloTimer -= deltaTime;
            if (bird.soloTimer <= 0.0f)
            {
                bird.isSolo = false;  // Rejoin the flock
            }
        }

        // Calculate flocking forces (only for non-solo birds)
        ImVec2 totalForce = ImVec2(0.0f, 0.0f);

        if (!bird.isSolo && flock.getCount() > 1)
        {
            ImVec2 sep = separation(bird);
            ImVec2 ali = alignment(bird);
            ImVec2 coh = cohesion(bird);

            totalForce.x = sep.x * settings.separationWeight +
                           ali.x * settings.alignmentWeight +
                           coh.x * settings.cohesionWeight;
            totalForce.y = sep.y * settings.separationWeight +
                           ali.y * settings.alignmentWeight +
                           coh.y * settings.cohesionWeight;
        }

        // Always apply edge avoidance
        ImVec2 edge = edgeAvoidance(bird);
        totalForce.x += edge.x * settings.edgeAvoidanceWeight;
        totalForce.y += edge.y * settings.edgeAvoidanceWeight;

        // Add some randomness for natural movement
        totalForce.x += (floatDist(rng) - 0.5f) * 0.1f;
        totalForce.y += (floatDist(rng) - 0.5f) * 0.1f;

        // Limit the steering force
        totalForce = limitMagnitude(totalForce, settings.maxForce);

        // Apply force to velocity
        bird.velocity.x += totalForce.x * deltaTime;
        bird.velocity.y += totalForce.y * deltaTime;

        // Limit speed
        bird.velocity = limitMagnitude(bird.velocity, bird.maxSpeed);

        // Update position
        bird.position.x += bird.velocity.x * deltaTime;
        bird.position.y += bird.velocity.y * deltaTime;

        // Update wing animation based on speed
        float speed = magnitude(bird.velocity);
        float wingSpeed = 8.0f + speed * 0.1f;  // Faster flapping when moving fast
        bird.wingPhase += wingSpeed * deltaTime;
    }

    void FlockingBirdsBackground::drawBird(ImDrawList* drawList, const Bird& bird)
    {
        // Calculate bird direction angle
        float angle = std::atan2(bird.velocity.y, bird.velocity.x);

        // Wing flapping animation
        float wingFlap = std::sin(bird.wingPhase) * 0.3f;  // Wing angle variation

        // Apply life-based alpha for fade-in
        ImVec4 birdColor = ImGui::ColorConvertU32ToFloat4(bird.color);
        birdColor.w = bird.life * 0.7f;  // Semi-transparent
        ImU32 finalColor = ImGui::ColorConvertFloat4ToU32(birdColor);

        // Draw simple bird silhouette (V-shape with animated wings)
        ImVec2 center = bird.position;
        float size = bird.size;

        // Calculate wing positions
        float leftWingAngle = angle + 2.4f + wingFlap;   // ~45 degrees + flap
        float rightWingAngle = angle - 2.4f - wingFlap;  // ~-45 degrees - flap

        // Wing vectors
        ImVec2 leftWing = ImVec2(std::cos(leftWingAngle) * size, std::sin(leftWingAngle) * size);
        ImVec2 rightWing = ImVec2(std::cos(rightWingAngle) * size, std::sin(rightWingAngle) * size);

        // Body tip (front of bird)
        ImVec2 bodyTip = ImVec2(std::cos(angle) * size * 0.3f, std::sin(angle) * size * 0.3f);

        // Draw the bird as two lines forming a V
        drawList->AddLine(
            ImVec2(center.x + bodyTip.x, center.y + bodyTip.y),
            ImVec2(center.x - leftWing.x, center.y - leftWing.y),
            finalColor,
            2.0f);

        drawList->AddLine(
            ImVec2(center.x + bodyTip.x, center.y + bodyTip.y),
            ImVec2(center.x - rightWing.x, center.y - rightWing.y),
            finalColor,
            2.0f);
    }

    // Flocking Algorithm Implementation (Boids)

    ImVec2 FlockingBirdsBackground::separation(const Bird& bird)
    {
        auto neighbors = getNeighbors(bird, settings.separationRadius);
        if (neighbors.isEmpty())
            return ImVec2(0.0f, 0.0f);

        ImVec2 steer = ImVec2(0.0f, 0.0f);

        for (const Bird* neighbor : neighbors)
        {
            ImVec2 diff = ImVec2(bird.position.x - neighbor->position.x,
                                 bird.position.y - neighbor->position.y);
            float d = magnitude(diff);

            if (d > 0.0f)
            {
                diff = normalize(diff);
                diff.x /= d;  // Weight by distance (closer = stronger force)
                diff.y /= d;
                steer.x += diff.x;
                steer.y += diff.y;
            }
        }

        if (magnitude(steer) > 0.0f)
        {
            steer = normalize(steer);
            steer.x *= bird.maxSpeed;
            steer.y *= bird.maxSpeed;

            // Steering = desired - velocity
            steer.x -= bird.velocity.x;
            steer.y -= bird.velocity.y;
        }

        return steer;
    }

    ImVec2 FlockingBirdsBackground::alignment(const Bird& bird)
    {
        auto neighbors = getNeighbors(bird, settings.alignmentRadius);
        if (neighbors.isEmpty())
            return ImVec2(0.0f, 0.0f);

        ImVec2 sum = ImVec2(0.0f, 0.0f);

        for (const Bird* neighbor : neighbors)
        {
            sum.x += neighbor->velocity.x;
            sum.y += neighbor->velocity.y;
        }

        sum.x /= neighbors.getCount();
        sum.y /= neighbors.getCount();

        sum = normalize(sum);
        sum.x *= bird.maxSpeed;
        sum.y *= bird.maxSpeed;

        // Steering = desired - velocity
        ImVec2 steer = ImVec2(sum.x - bird.velocity.x, sum.y - bird.velocity.y);
        return steer;
    }

    ImVec2 FlockingBirdsBackground::cohesion(const Bird& bird)
    {
        auto neighbors = getNeighbors(bird, settings.cohesionRadius);
        if (neighbors.isEmpty())
            return ImVec2(0.0f, 0.0f);

        ImVec2 center = ImVec2(0.0f, 0.0f);

        for (const Bird* neighbor : neighbors)
        {
            center.x += neighbor->position.x;
            center.y += neighbor->position.y;
        }

        center.x /= neighbors.getCount();
        center.y /= neighbors.getCount();

        // Seek towards center
        ImVec2 desired = ImVec2(center.x - bird.position.x, center.y - bird.position.y);
        desired = normalize(desired);
        desired.x *= bird.maxSpeed;
        desired.y *= bird.maxSpeed;

        // Steering = desired - velocity
        ImVec2 steer = ImVec2(desired.x - bird.velocity.x, desired.y - bird.velocity.y);
        return steer;
    }

    ImVec2 FlockingBirdsBackground::edgeAvoidance(const Bird& bird)
    {
        ImVec2 steer = ImVec2(0.0f, 0.0f);
        float distance = settings.edgeAvoidanceDistance;

        // Left edge
        if (bird.position.x < distance)
        {
            steer.x += (distance - bird.position.x) / distance;
        }
        // Right edge
        if (bird.position.x > currentSize.x - distance)
        {
            steer.x -= (bird.position.x - (currentSize.x - distance)) / distance;
        }
        // Top edge
        if (bird.position.y < distance)
        {
            steer.y += (distance - bird.position.y) / distance;
        }
        // Bottom edge
        if (bird.position.y > currentSize.y - distance)
        {
            steer.y -= (bird.position.y - (currentSize.y - distance)) / distance;
        }

        return steer;
    }

    Vector<const Bird*> FlockingBirdsBackground::getNeighbors(const Bird& bird, float radius)
    {
        Vector<const Bird*> neighbors;

        for (const auto& other : flock)
        {
            if (&other == &bird)
                continue;  // Skip self

            float d = distance(bird.position, other.position);
            if (d < radius)
            {
                neighbors.append(&other);
            }
        }

        return neighbors;
    }

    // Vector Helper Functions

    ImVec2 FlockingBirdsBackground::limitMagnitude(ImVec2 vector, float maxMag)
    {
        float mag = magnitude(vector);
        if (mag > maxMag)
        {
            vector.x = (vector.x / mag) * maxMag;
            vector.y = (vector.y / mag) * maxMag;
        }
        return vector;
    }

    float FlockingBirdsBackground::distance(ImVec2 a, ImVec2 b)
    {
        float dx = a.x - b.x;
        float dy = a.y - b.y;
        return std::sqrt(dx * dx + dy * dy);
    }

    float FlockingBirdsBackground::magnitude(ImVec2 vector)
    {
        return std::sqrt(vector.x * vector.x + vector.y * vector.y);
    }

    ImVec2 FlockingBirdsBackground::normalize(ImVec2 vector)
    {
        float mag = magnitude(vector);
        if (mag > 0.0f)
        {
            vector.x /= mag;
            vector.y /= mag;
        }
        return vector;
    }

    ImU32 FlockingBirdsBackground::generateBirdColor()
    {
        // Generate natural bird colors
        ImVec4 color;

        float colorChoice = floatDist(rng);

        if (colorChoice < 0.4f)
        {
            // Black/dark gray
            color = ImVec4(0.1f, 0.1f, 0.1f, 1.0f);
        }
        else if (colorChoice < 0.7f)
        {
            // Dark brown
            color = ImVec4(0.3f, 0.2f, 0.1f, 1.0f);
        }
        else
        {
            // Use theme accent color for some variety
            ImVec4 accent = ThemeManager::get().getAccentColor();
            color = ImVec4(
                accent.x * 0.5f + 0.1f,
                accent.y * 0.5f + 0.1f,
                accent.z * 0.5f + 0.1f,
                1.0f);
        }

        return ImGui::ColorConvertFloat4ToU32(color);
    }

    bool FlockingBirdsBackground::isOutOfBounds(const Bird& bird, ImVec2 const& origin, ImVec2 const& size)
    {
        // Remove birds that have flown far off screen
        float margin = 100.0f;
        return bird.position.x < -margin ||
               bird.position.x > size.x + margin ||
               bird.position.y < -margin ||
               bird.position.y > size.y + margin;
    }
}
