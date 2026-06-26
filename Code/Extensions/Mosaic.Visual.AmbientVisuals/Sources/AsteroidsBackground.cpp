#include "AsteroidsBackground.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/MathUtilities.hpp"
#include "Mosaic/Graphics/GraphicsUtilities.hpp"

#include <algorithm>

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(AsteroidsBackgroundProvider)
    namespace
    {
        constexpr char const* VertexShader = R"(
            #version 330 core
            layout(location = 0) in vec2 aPos;
            out vec2 vUV;
            
            void main()
            {
                vUV = aPos * 0.5 + 0.5;
                gl_Position = vec4(aPos, 0.0, 1.0);
            }
        )";

        constexpr char const* FragmentShader = R"(
            #version 330 core
            in vec2 vUV;
            out vec4 FragColor;
            
            uniform vec2 uResolution;
            uniform float uTime;
            
            // Spaceship
            uniform vec2 uSpaceshipPos;
            uniform float uSpaceshipAngle;
            uniform float uSpaceshipSize;
            uniform float uThrustEffect;
            
            // Asteroids (up to 20)
            uniform vec2 uAsteroidPos[20];
            uniform float uAsteroidAngle[20];
            uniform float uAsteroidSize[20];
            
            // Bullets (up to 10)  
            uniform vec2 uBulletPos[10];
            uniform float uBulletActive[10];
            
            // Particles (up to 100)
            uniform vec2 uParticlePos[100];
            uniform float uParticleLife[100];
            
            // Math utilities
            vec2 rotate(vec2 p, float angle)
            {
                float c = cos(angle);
                float s = sin(angle);
                return vec2(p.x * c - p.y * s, p.x * s + p.y * c);
            }
            
            // Line drawing function
            float line(vec2 p, vec2 a, vec2 b, float thickness)
            {
                vec2 pa = p - a;
                vec2 ba = b - a;
                float h = clamp(dot(pa, ba) / dot(ba, ba), 0.0, 1.0);
                float d = length(pa - ba * h);
                return 1.0 - smoothstep(0.0, thickness, d);
            }
            
            // Vector spaceship (classic triangle)
            float renderSpaceship(vec2 p, vec2 pos, float angle, float size)
            {
                p = p - pos;
                p = rotate(p, -angle);
                
                // Classic spaceship triangle points
                vec2 nose = vec2(0.0, -size);
                vec2 leftWing = vec2(-size * 0.7, size * 0.5);
                vec2 rightWing = vec2(size * 0.7, size * 0.5);
                vec2 leftBack = vec2(-size * 0.3, size * 0.2);
                vec2 rightBack = vec2(size * 0.3, size * 0.2);
                
                float ship = 0.0;
                ship = max(ship, line(p, nose, leftWing, 2.0));      // Left side
                ship = max(ship, line(p, nose, rightWing, 2.0));     // Right side  
                ship = max(ship, line(p, leftWing, leftBack, 2.0));  // Left back
                ship = max(ship, line(p, rightWing, rightBack, 2.0)); // Right back
                ship = max(ship, line(p, leftBack, rightBack, 2.0));  // Back line
                
                return ship;
            }
            
            // Vector thruster flame
            float renderThruster(vec2 p, vec2 pos, float angle, float size, float intensity)
            {
                p = p - pos;
                p = rotate(p, -angle);
                
                vec2 leftBack = vec2(-size * 0.3, size * 0.2);
                vec2 rightBack = vec2(size * 0.3, size * 0.2);
                vec2 flameCenter = vec2(0.0, size * (0.8 + intensity * 0.4));
                vec2 flameLeft = vec2(-size * 0.1, size * (0.6 + intensity * 0.2));
                vec2 flameRight = vec2(size * 0.1, size * (0.6 + intensity * 0.2));
                
                float flame = 0.0;
                flame = max(flame, line(p, leftBack, flameCenter, 2.0));
                flame = max(flame, line(p, rightBack, flameCenter, 2.0));
                flame = max(flame, line(p, leftBack, flameLeft, 1.5));
                flame = max(flame, line(p, rightBack, flameRight, 1.5));
                
                return flame * intensity;
            }
            
            // Vector asteroid (angular polygon)
            float renderAsteroid(vec2 p, vec2 pos, float angle, float size)
            {
                p = p - pos;
                p = rotate(p, -angle);
                
                // Create angular asteroid shape based on size
                float asteroid = 0.0;
                
                if (size >= 2.8) // Large asteroid
                {
                    vec2 points[8];
                    points[0] = vec2(0.0, -size * 15.0);
                    points[1] = vec2(size * 12.0, -size * 8.0);
                    points[2] = vec2(size * 15.0, size * 3.0);
                    points[3] = vec2(size * 8.0, size * 14.0);
                    points[4] = vec2(-size * 2.0, size * 15.0);
                    points[5] = vec2(-size * 13.0, size * 9.0);
                    points[6] = vec2(-size * 15.0, -size * 2.0);
                    points[7] = vec2(-size * 9.0, -size * 12.0);
                    
                    for (int i = 0; i < 8; i++)
                    {
                        asteroid = max(asteroid, line(p, points[i], points[(i + 1) % 8], 2.0));
                    }
                }
                else if (size >= 1.8) // Medium asteroid
                {
                    vec2 points[6];
                    points[0] = vec2(0.0, -size * 15.0);
                    points[1] = vec2(size * 13.0, -size * 5.0);
                    points[2] = vec2(size * 12.0, size * 10.0);
                    points[3] = vec2(-size * 4.0, size * 15.0);
                    points[4] = vec2(-size * 14.0, size * 2.0);
                    points[5] = vec2(-size * 8.0, -size * 13.0);
                    
                    for (int i = 0; i < 6; i++)
                    {
                        asteroid = max(asteroid, line(p, points[i], points[(i + 1) % 6], 2.0));
                    }
                }
                else // Small asteroid
                {
                    vec2 points[4];
                    points[0] = vec2(0.0, -size * 15.0);
                    points[1] = vec2(size * 12.0, size * 3.0);
                    points[2] = vec2(-size * 5.0, size * 15.0);
                    points[3] = vec2(-size * 13.0, -size * 6.0);
                    
                    for (int i = 0; i < 4; i++)
                    {
                        asteroid = max(asteroid, line(p, points[i], points[(i + 1) % 4], 2.0));
                    }
                }
                
                return asteroid;
            }
            
            void main()
            {
                vec2 uv = vUV;
                vec2 pixel = uv * uResolution;
                
                vec3 color = vec3(0.0); // Black background
                
                // Render spaceship (only if alive - size will be 0 when dead)
                if (uSpaceshipSize > 0.0)
                {
                    float spaceshipShape = renderSpaceship(pixel, uSpaceshipPos, uSpaceshipAngle, uSpaceshipSize);
                    color = max(color, vec3(spaceshipShape));
                    
                    // Render engine thrust
                    if (uThrustEffect > 0.0)
                    {
                        float thrusterShape = renderThruster(pixel, uSpaceshipPos, uSpaceshipAngle, uSpaceshipSize, uThrustEffect);
                        color = max(color, vec3(thrusterShape));
                    }
                }
                
                // Render asteroids
                for (int i = 0; i < 20; i++)
                {
                    if (uAsteroidSize[i] > 0.0)
                    {
                        float asteroidShape = renderAsteroid(pixel, uAsteroidPos[i], uAsteroidAngle[i], uAsteroidSize[i]);
                        color = max(color, vec3(asteroidShape));
                    }
                }
                
                // Render bullets (small dots)
                for (int i = 0; i < 10; i++)
                {
                    if (uBulletActive[i] > 0.0)
                    {
                        float dist = distance(pixel, uBulletPos[i]);
                        float bulletShape = 1.0 - smoothstep(1.0, 3.0, dist);
                        color = max(color, vec3(bulletShape));
                    }
                }
                
                // Render particles (explosion debris)
                for (int i = 0; i < 100; i++)
                {
                    if (uParticleLife[i] > 0.0)
                    {
                        float dist = distance(pixel, uParticlePos[i]);
                        float particleShape = (1.0 - smoothstep(0.5, 2.0, dist)) * uParticleLife[i];
                        color = max(color, vec3(particleShape));
                    }
                }
                
                FragColor = vec4(color, 1.0);
            }
        )";
    }

    bool AsteroidsBackground::initialize()
    {
        gameStarted = false;
        score = 0;

        asteroids.resize(MAX_ASTEROIDS);
        bullets.resize(MAX_BULLETS);
        particles.resize(MAX_PARTICLES);

        return true;
    }

    void AsteroidsBackground::finalize()
    {
        if (glTextureId != 0)
        {
            glDeleteTextures(1, &glTextureId);
            glTextureId = 0;
        }

        if (glFbo != 0)
        {
            glDeleteFramebuffers(1, &glFbo);
            glFbo = 0;
        }

        if (glVao != 0)
        {
            glDeleteVertexArrays(1, &glVao);
            glVao = 0;
        }

        if (glVbo != 0)
        {
            glDeleteBuffers(1, &glVbo);
            glVbo = 0;
        }

        if (glProgram != 0)
        {
            glDeleteProgram(glProgram);
            glProgram = 0;
        }
    }

    void AsteroidsBackground::initializeGame(ImVec2 const& size)
    {
        // Initialize spaceship at center
        spaceship.x = size.x * 0.5f;
        spaceship.y = size.y * 0.5f;
        spaceship.angle = 0.0f;
        spaceship.velocityX = 0.0f;
        spaceship.velocityY = 0.0f;
        spaceship.thrusting = false;
        spaceship.thrustTime = 0.0f;
        spaceship.nextShootTime = 0.0f;
        spaceship.turnDirection = 0.0f;
        spaceship.alive = true;
        spaceship.respawnTime = 0.0f;

        // Spawn initial asteroids
        for (int i = 0; i < 8; i++)
        {
            float angle = i * (2.0f * MathUtilities::Pi / 8.0f);
            float distance = 150.0f + i * 30.0f;
            float x = spaceship.x + std::cos(angle) * distance;
            float y = spaceship.y + std::sin(angle) * distance;
            wrapPosition(x, y, size);
            spawnAsteroid(x, y, 3); // Large asteroids
        }

        // Clear bullets and particles
        for (auto& bullet : bullets)
        {
            bullet.active = false;
        }

        for (auto& particle : particles)
        {
            particle.active = false;
        }

        gameStarted = true;
    }

    void AsteroidsBackground::spawnAsteroid(float x, float y, int size, float velocityX, float velocityY)
    {
        for (auto& asteroid : asteroids)
        {
            if (!asteroid.active)
            {
                asteroid.x = x;
                asteroid.y = y;
                asteroid.size = static_cast<float>(size);
                asteroid.angle = 0.0f;
                asteroid.active = true;

                if (velocityX == 0.0f && velocityY == 0.0f)
                {
                    std::uniform_real_distribution<float> speedDist(20.0f, 60.0f);
                    std::uniform_real_distribution<float> angleDist(0.0f, 2.0f * MathUtilities::Pi);
                    float speed = speedDist(rng);
                    float angle = angleDist(rng);
                    asteroid.velocityX = std::cos(angle) * speed;
                    asteroid.velocityY = std::sin(angle) * speed;
                }
                else
                {
                    asteroid.velocityX = velocityX;
                    asteroid.velocityY = velocityY;
                }

                std::uniform_real_distribution<float> angVelDist(-2.0f, 2.0f);
                asteroid.angularVelocity = angVelDist(rng);
                break;
            }
        }
    }

    void AsteroidsBackground::shootBullet()
    {
        for (auto& bullet : bullets)
        {
            if (!bullet.active)
            {
                bullet.x = spaceship.x;
                bullet.y = spaceship.y;
                float speed = 300.0f;

                // When angle = 0, ship points UP
                bullet.velocityX = std::cos(spaceship.angle - MathUtilities::Pi2) * speed;
                bullet.velocityY = std::sin(spaceship.angle - MathUtilities::Pi2) * speed;
                bullet.life = 2.0f; // 2 seconds
                bullet.active = true;
                break;
            }
        }
    }

    void AsteroidsBackground::createExplosion(float x, float y, int intensity)
    {
        std::uniform_real_distribution<float> speedDist(50.0f, 150.0f);
        std::uniform_real_distribution<float> angleDist(0.0f, 2.0f * MathUtilities::Pi);
        std::uniform_real_distribution<float> lifeDist(0.5f, 1.5f);

        for (int i = 0; i < intensity; i++)
        {
            for (auto& particle : particles)
            {
                if (!particle.active)
                {
                    particle.x = x;
                    particle.y = y;
                    float speed = speedDist(rng);
                    float angle = angleDist(rng);
                    particle.velocityX = std::cos(angle) * speed;
                    particle.velocityY = std::sin(angle) * speed;
                    particle.maxLife = lifeDist(rng);
                    particle.life = particle.maxLife;
                    particle.active = true;
                    break;
                }
            }
        }
    }

    float AsteroidsBackground::distanceSquared(float x1, float y1, float x2, float y2)
    {
        float dx = x2 - x1;
        float dy = y2 - y1;
        return dx * dx + dy * dy;
    }

    void AsteroidsBackground::wrapPosition(float& x, float& y, ImVec2 const& size)
    {
        if (x < 0.0f)
            x += size.x;
        if (x >= size.x)
            x -= size.x;
        if (y < 0.0f)
            y += size.y;
        if (y >= size.y)
            y -= size.y;
    }

    void AsteroidsBackground::updateSpaceship(float deltaTime, ImVec2 const& size)
    {
        // Handle respawn if dead
        if (!spaceship.alive)
        {
            spaceship.respawnTime -= deltaTime;
            if (spaceship.respawnTime <= 0.0f)
            {
                // Respawn in center, check it's safe
                float centerX = size.x * 0.5f;
                float centerY = size.y * 0.5f;
                bool safeToRespawn = true;

                for (const auto& asteroid : asteroids)
                {
                    if (asteroid.active)
                    {
                        float dist = std::sqrt(distanceSquared(centerX, centerY, asteroid.x, asteroid.y));
                        if (dist < asteroid.size * 20.0f + spaceship.size + 50.0f) // Extra safety margin
                        {
                            safeToRespawn = false;
                            break;
                        }
                    }
                }

                if (safeToRespawn)
                {
                    spaceship.x = centerX;
                    spaceship.y = centerY;
                    spaceship.angle = 0.0f;
                    spaceship.velocityX = 0.0f;
                    spaceship.velocityY = 0.0f;
                    spaceship.alive = true;
                    spaceship.respawnTime = 0.0f;
                }
                else
                {
                    spaceship.respawnTime = 0.5f; // Try again in half second
                }
            }

            return; // Don't update AI when dead
        }

        // Smart AI behavior
        std::uniform_real_distribution<float> randomDist(0.0f, 1.0f);

        // === THREAT ASSESSMENT ===
        struct ThreatInfo
        {
            float distance;
            float angle;
            float size;
            float danger;
            bool blocking;
        };

        Vector<ThreatInfo> threats;
        float closestThreat = 999999.0f;

        for (const auto& asteroid : asteroids)
        {
            if (asteroid.active)
            {
                float dist = std::sqrt(distanceSquared(spaceship.x, spaceship.y, asteroid.x, asteroid.y));
                float angleToAsteroid = std::atan2(asteroid.y - spaceship.y, asteroid.x - spaceship.x);
                float asteroidRadius = asteroid.size * 15.0f;

                // Calculate danger score (closer + larger = more dangerous)
                float danger = (asteroidRadius / dist) * asteroid.size;

                // Check if asteroid is in our path (within 45 degrees ahead)
                float angleDiff = angleToAsteroid - spaceship.angle;
                while (angleDiff > MathUtilities::Pi)
                    angleDiff -= 2.0f * MathUtilities::Pi;
                while (angleDiff < -MathUtilities::Pi)
                    angleDiff += 2.0f * MathUtilities::Pi;
                bool inPath = std::abs(angleDiff) < 0.785f; // 45 degrees

                threats.append({dist, angleToAsteroid, asteroid.size, danger, inPath});
                if (dist < closestThreat)
                    closestThreat = dist;
            }
        }

        // Sort threats by danger level
        std::sort(threats.begin(), threats.end(), [](const ThreatInfo& a, const ThreatInfo& b)
                  {
                      return a.danger > b.danger;
                  });

        // === STRATEGIC NAVIGATION ===
        float desiredAngle = spaceship.angle;
        bool needsAvoidance = false;
        bool shouldThrust = false;
        float urgency = 0.0f;

        // Check for immediate threats
        for (const auto& threat : threats)
        {
            float dangerDist = threat.size * 20.0f + spaceship.size + 40.0f;

            if (threat.distance < dangerDist)
            {
                needsAvoidance = true;
                urgency = std::max(urgency, 1.0f - (threat.distance / dangerDist));

                // Find best escape angle by checking multiple directions
                float bestAngle = threat.angle + MathUtilities::Pi; // Default: away from threat
                float bestClearance = 0.0f;

                for (int i = 0; i < 8; i++)
                {
                    float testAngle = threat.angle + (i * 0.785f); // Every 45 degrees
                    float clearance = 999999.0f;

                    // Check clearance in this direction
                    for (const auto& other : threats)
                    {
                        float angleToOther = std::atan2(
                            other.distance * std::sin(other.angle - testAngle),
                            other.distance * std::cos(other.angle - testAngle));
                        if (std::abs(angleToOther) < 0.785f) // Would intersect path
                        {
                            clearance = std::min(clearance, other.distance);
                        }
                    }

                    if (clearance > bestClearance)
                    {
                        bestClearance = clearance;
                        bestAngle = testAngle;
                    }
                }

                desiredAngle = bestAngle;
                shouldThrust = urgency > 0.5f; // Thrust hard when in danger
                break;
            }
        }

        // === STRATEGIC POSITIONING ===
        if (!needsAvoidance)
        {
            // Find best asteroid to engage (prioritize close ones in shooting range)
            float bestTargetScore = 0.0f;
            float targetAngle = spaceship.angle;
            bool foundShootableTarget = false;
            bool foundTarget = false;

            for (const auto& asteroid : asteroids)
            {
                if (asteroid.active)
                {
                    float dist = std::sqrt(distanceSquared(spaceship.x, spaceship.y, asteroid.x, asteroid.y));
                    float angleToAsteroid = std::atan2(asteroid.y - spaceship.y, asteroid.x - spaceship.x);

                    // Prioritize asteroids that are in shooting range
                    if (dist < 250.0f)
                    {
                        float score = asteroid.size * (250.0f - dist);
                        if (score > bestTargetScore)
                        {
                            bestTargetScore = score;
                            targetAngle = angleToAsteroid;
                            foundShootableTarget = true;
                            foundTarget = true;
                        }
                    }
                    else if (!foundShootableTarget)
                    {
                        // If no close targets, just hunt the nearest
                        float score = 1000.0f - dist;
                        if (score > bestTargetScore)
                        {
                            bestTargetScore = score;
                            targetAngle = angleToAsteroid;
                            foundTarget = true;
                        }
                    }
                }
            }

            if (foundTarget)
            {
                // Calculate how well we're aimed at the target
                float aimDiff = targetAngle - spaceship.angle;
                while (aimDiff > MathUtilities::Pi)
                    aimDiff -= 2.0f * MathUtilities::Pi;
                while (aimDiff < -MathUtilities::Pi)
                    aimDiff += 2.0f * MathUtilities::Pi;

                bool wellAimed = std::abs(aimDiff) < 0.1f; // Within ~6 degrees

                // Always turn toward target
                desiredAngle = targetAngle;

                // Only thrust if not well-aimed or if target is far
                if (foundShootableTarget)
                {
                    shouldThrust = !wellAimed || bestTargetScore < 500.0f || randomDist(rng) < 0.4f;
                }
                else
                {
                    shouldThrust = randomDist(rng) < 0.8f; // Move toward distant targets
                }
            }
            else
            {
                // No asteroids - stay near center and patrol
                float centerX = size.x * 0.5f;
                float centerY = size.y * 0.5f;
                float distFromCenter = std::sqrt(distanceSquared(spaceship.x, spaceship.y, centerX, centerY));

                if (distFromCenter > std::min(size.x, size.y) * 0.4f)
                {
                    desiredAngle = std::atan2(centerY - spaceship.y, centerX - spaceship.x);
                    shouldThrust = true;
                }
                else
                {
                    // Active patrol pattern
                    aiChangeDirectionTime -= deltaTime;

                    if (aiChangeDirectionTime <= 0.0f)
                    {
                        aiChangeDirectionTime = randomDist(rng) * 2.0f + 1.0f;
                        desiredAngle = randomDist(rng) * 2.0f * MathUtilities::Pi;
                    }
                    shouldThrust = randomDist(rng) < 0.5f;
                }
            }
        }

        // === SMART TURNING ===
        float turnSpeed = 4.0f + urgency * 2.0f; // Turn faster when in danger
        float angleDiff = desiredAngle - spaceship.angle;
        while (angleDiff > MathUtilities::Pi)
            angleDiff -= 2.0f * MathUtilities::Pi;
        while (angleDiff < -MathUtilities::Pi)
            angleDiff += 2.0f * MathUtilities::Pi;

        if (std::abs(angleDiff) > 0.05f)
        {
            if (angleDiff > 0.0f)
                spaceship.angle += turnSpeed * deltaTime;
            else
                spaceship.angle -= turnSpeed * deltaTime;
        }

        // === VELOCITY MANAGEMENT ===
        float currentSpeed = std::sqrt(spaceship.velocityX * spaceship.velocityX + spaceship.velocityY * spaceship.velocityY);
        float maxSpeed = 150.0f;

        // Thrust strategically
        spaceship.thrusting = shouldThrust && (currentSpeed < maxSpeed || needsAvoidance);

        if (spaceship.thrusting)
        {
            spaceship.thrustTime = 0.2f;
            float thrust = 200.0f;
            spaceship.velocityX += std::cos(spaceship.angle) * thrust * deltaTime;
            spaceship.velocityY += std::sin(spaceship.angle) * thrust * deltaTime;
        }

        spaceship.thrustTime = std::max(0.0f, spaceship.thrustTime - deltaTime);

        // Apply drag
        spaceship.velocityX *= 0.99f;
        spaceship.velocityY *= 0.99f;

        // Update position
        spaceship.x += spaceship.velocityX * deltaTime;
        spaceship.y += spaceship.velocityY * deltaTime;

        wrapPosition(spaceship.x, spaceship.y, size);

        // === DIRECTIONAL SHOOTING (Only shoot where facing!) ===
        spaceship.nextShootTime -= deltaTime;
        if (spaceship.nextShootTime <= 0.0f)
        {
            // Only shoot if we're actually aiming at an asteroid
            bool shouldShoot = false;

            for (const auto& asteroid : asteroids)
            {
                if (asteroid.active)
                {
                    float dist = std::sqrt(distanceSquared(spaceship.x, spaceship.y, asteroid.x, asteroid.y));
                    float angleToAsteroid = std::atan2(asteroid.y - spaceship.y, asteroid.x - spaceship.x);

                    // Check if we're PRECISELY aiming at this asteroid
                    float aimDiff = angleToAsteroid - spaceship.angle;
                    while (aimDiff > MathUtilities::Pi)
                        aimDiff -= 2.0f * MathUtilities::Pi;
                    while (aimDiff < -MathUtilities::Pi)
                        aimDiff += 2.0f * MathUtilities::Pi;

                    // Only shoot if very closely aligned (within ~6 degrees) and in range
                    if (std::abs(aimDiff) < 0.1f && dist < 250.0f)
                    {
                        shouldShoot = true;
                        break;
                    }
                }
            }

            if (shouldShoot)
            {
                shootBullet();
                spaceship.nextShootTime = 0.2f + randomDist(rng) * 0.3f;
            }
            else
            {
                spaceship.nextShootTime = 0.1f; // Check again soon
            }
        }
    }

    void AsteroidsBackground::updateAsteroids(float deltaTime, ImVec2 const& size)
    {
        for (auto& asteroid : asteroids)
        {
            if (asteroid.active)
            {
                asteroid.x += asteroid.velocityX * deltaTime;
                asteroid.y += asteroid.velocityY * deltaTime;
                asteroid.angle += asteroid.angularVelocity * deltaTime;

                wrapPosition(asteroid.x, asteroid.y, size);
            }
        }
    }

    void AsteroidsBackground::updateBullets(float deltaTime, ImVec2 const& size)
    {
        for (auto& bullet : bullets)
        {
            if (bullet.active)
            {
                bullet.x += bullet.velocityX * deltaTime;
                bullet.y += bullet.velocityY * deltaTime;
                bullet.life -= deltaTime;

                wrapPosition(bullet.x, bullet.y, size);

                if (bullet.life <= 0.0f)
                {
                    bullet.active = false;
                }
            }
        }
    }

    void AsteroidsBackground::updateParticles(float deltaTime)
    {
        for (auto& particle : particles)
        {
            if (particle.active)
            {
                particle.x += particle.velocityX * deltaTime;
                particle.y += particle.velocityY * deltaTime;
                particle.life -= deltaTime;

                if (particle.life <= 0.0f)
                {
                    particle.active = false;
                }
            }
        }
    }

    void AsteroidsBackground::checkCollisions(ImVec2 const& size)
    {
        // Spaceship-asteroid collisions
        if (spaceship.alive)
        {
            for (const auto& asteroid : asteroids)
            {
                if (asteroid.active)
                {
                    float asteroidRadius = asteroid.size * 15.0f;
                    float spaceshipRadius = spaceship.size;
                    float dist = std::sqrt(distanceSquared(spaceship.x, spaceship.y, asteroid.x, asteroid.y));

                    if (dist < (asteroidRadius + spaceshipRadius))
                    {
                        // Spaceship hit asteroid!
                        spaceship.alive = false;
                        spaceship.respawnTime = 1.0f; // Respawn after 3 seconds
                        spaceship.velocityX = 0.0f;
                        spaceship.velocityY = 0.0f;
                        spaceship.thrusting = false;

                        // Create explosion at spaceship position
                        createExplosion(spaceship.x, spaceship.y, 15);

                        break; // Stop checking once ship is destroyed
                    }
                }
            }
        }

        // Bullet-asteroid collisions
        for (auto& bullet : bullets)
        {
            if (!bullet.active)
                continue;

            for (auto& asteroid : asteroids)
            {
                if (!asteroid.active)
                    continue;

                float asteroidRadius = asteroid.size * 15.0f;
                float dist = std::sqrt(distanceSquared(bullet.x, bullet.y, asteroid.x, asteroid.y));

                if (dist < asteroidRadius)
                {
                    // Bullet hits asteroid
                    bullet.active = false;
                    asteroid.active = false;

                    createExplosion(asteroid.x, asteroid.y, static_cast<int>(asteroid.size * 3));

                    // Split asteroid if large enough
                    if (asteroid.size > 1)
                    {
                        int newSize = static_cast<int>(asteroid.size) - 1;
                        for (int i = 0; i < 2; i++)
                        {
                            std::uniform_real_distribution<float> angleDist(0.0f, 2.0f * MathUtilities::Pi);
                            float angle = angleDist(rng);
                            float speed = 80.0f;
                            float offsetX = std::cos(angle) * 20.0f;
                            float offsetY = std::sin(angle) * 20.0f;

                            spawnAsteroid(
                                asteroid.x + offsetX,
                                asteroid.y + offsetY,
                                newSize,
                                std::cos(angle) * speed,
                                std::sin(angle) * speed);
                        }
                    }

                    score += static_cast<int>(asteroid.size * 10);
                    break;
                }
            }
        }

        // Respawn asteroids if all destroyed
        bool anyActive = false;
        for (const auto& asteroid : asteroids)
        {
            if (asteroid.active)
            {
                anyActive = true;
                break;
            }
        }

        if (!anyActive)
        {
            // Spawn new wave
            for (int i = 0; i < 6; i++)
            {
                std::uniform_real_distribution<float> posDist(0.0f, 1.0f);
                float x = posDist(rng) * size.x;
                float y = posDist(rng) * size.y;

                // Don't spawn too close to spaceship
                while (distanceSquared(x, y, spaceship.x, spaceship.y) < 100.0f * 100.0f)
                {
                    x = posDist(rng) * size.x;
                    y = posDist(rng) * size.y;
                }

                spawnAsteroid(x, y, 3);
            }
        }
    }

    void AsteroidsBackground::updateGameLogic(float deltaTime, ImVec2 const& size)
    {
        if (!gameStarted)
        {
            initializeGame(size);
            return;
        }

        updateSpaceship(deltaTime, size);
        updateAsteroids(deltaTime, size);
        updateBullets(deltaTime, size);
        updateParticles(deltaTime);
        checkCollisions(size);
    }

    void AsteroidsBackground::update(ImVec2 const& desiredSize)
    {
        double const now = ImGui::GetTime();
        if (lastUpdateTime == 0.0)
        {
            lastUpdateTime = now;
        }
        float const deltaTime = static_cast<float>(now - lastUpdateTime);
        lastUpdateTime = now;
        animationTime += deltaTime;

        ensureResources(desiredSize);
        updateGameLogic(deltaTime, desiredSize);
    }

    void AsteroidsBackground::render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size)
    {
        if (glTextureId == 0 || rtWidth <= 0 || rtHeight <= 0)
        {
            return;
        }

        renderToTexture();

        drawList->AddImage(
            reinterpret_cast<ImTextureID>(static_cast<uint64>(glTextureId)),
            origin,
            ImVec2(origin.x + size.x, origin.y + size.y),
            ImVec2(0, 0),
            ImVec2(1, 1));
    }

    void AsteroidsBackground::ensureResources(ImVec2 const& desiredSize)
    {
        int width = static_cast<int>(desiredSize.x);
        int height = static_cast<int>(desiredSize.y);

        if (width <= 0 || height <= 0)
        {
            return;
        }

        bool needsResize = (rtWidth != width || rtHeight != height);
        bool needsInit = (glTextureId == 0);

        if (needsInit)
        {
            glProgram = Graphics::ShaderUtilities::createProgram(VertexShader, FragmentShader);
            if (glProgram == 0)
            {
                MOSAIC_LOG_ERROR("AsteroidsBackground", "Failed to create shader program");
                return;
            }

            glGenVertexArrays(1, &glVao);
            glGenBuffers(1, &glVbo);

            glBindVertexArray(glVao);
            glBindBuffer(GL_ARRAY_BUFFER, glVbo);

            float vertices[] = {
                -1.0f, -1.0f, 1.0f, -1.0f, 1.0f, 1.0f, -1.0f, -1.0f, 1.0f, 1.0f, -1.0f, 1.0f};

            glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
            glEnableVertexAttribArray(0);
            glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);

            rtWidth = width;
            rtHeight = height;
        }

        if (needsResize || needsInit)
        {
            if (glTextureId != 0)
            {
                glDeleteTextures(1, &glTextureId);
                glTextureId = 0;
            }

            if (glFbo != 0)
            {
                glDeleteFramebuffers(1, &glFbo);
                glFbo = 0;
            }

            rtWidth = width;
            rtHeight = height;

            glGenTextures(1, &glTextureId);
            glBindTexture(GL_TEXTURE_2D, glTextureId);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, rtWidth, rtHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

            glGenFramebuffers(1, &glFbo);
            glBindFramebuffer(GL_FRAMEBUFFER, glFbo);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, glTextureId, 0);

            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glBindTexture(GL_TEXTURE_2D, 0);
        }
    }

    void AsteroidsBackground::renderToTexture()
    {
        if (glProgram == 0 || glFbo == 0)
        {
            return;
        }

        GLint prevFramebuffer, prevViewport[4];
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFramebuffer);
        glGetIntegerv(GL_VIEWPORT, prevViewport);

        glBindFramebuffer(GL_FRAMEBUFFER, glFbo);
        glViewport(0, 0, rtWidth, rtHeight);

        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        glUseProgram(glProgram);

        // Set basic uniforms
        glUniform2f(glGetUniformLocation(glProgram, "uResolution"), static_cast<float>(rtWidth), static_cast<float>(rtHeight));
        glUniform1f(glGetUniformLocation(glProgram, "uTime"), animationTime);

        // Spaceship uniforms
        glUniform2f(glGetUniformLocation(glProgram, "uSpaceshipPos"), spaceship.x, spaceship.y);
        glUniform1f(glGetUniformLocation(glProgram, "uSpaceshipAngle"), spaceship.angle);
        glUniform1f(glGetUniformLocation(glProgram, "uSpaceshipSize"), spaceship.alive ? spaceship.size : 0.0f);
        glUniform1f(glGetUniformLocation(glProgram, "uThrustEffect"), spaceship.alive ? (spaceship.thrustTime / 0.2f) : 0.0f);

        // Asteroid uniforms
        for (int i = 0; i < MAX_ASTEROIDS; i++)
        {
            if (i < asteroids.getCount() && asteroids[i].active)
            {
                glUniform2f(glGetUniformLocation(glProgram, ("uAsteroidPos[" + StringUtilities::toString(i) + "]").asPointer()),
                            asteroids[i].x,
                            asteroids[i].y);
                glUniform1f(glGetUniformLocation(glProgram, ("uAsteroidAngle[" + StringUtilities::toString(i) + "]").asPointer()),
                            asteroids[i].angle);
                glUniform1f(glGetUniformLocation(glProgram, ("uAsteroidSize[" + StringUtilities::toString(i) + "]").asPointer()),
                            asteroids[i].size);
            }
            else
            {
                glUniform2f(glGetUniformLocation(glProgram, ("uAsteroidPos[" + StringUtilities::toString(i) + "]").asPointer()), 0.0f, 0.0f);
                glUniform1f(glGetUniformLocation(glProgram, ("uAsteroidAngle[" + StringUtilities::toString(i) + "]").asPointer()), 0.0f);
                glUniform1f(glGetUniformLocation(glProgram, ("uAsteroidSize[" + StringUtilities::toString(i) + "]").asPointer()), 0.0f);
            }
        }

        // Bullet uniforms
        for (int i = 0; i < MAX_BULLETS; i++)
        {
            if (i < bullets.getCount() && bullets[i].active)
            {
                glUniform2f(glGetUniformLocation(glProgram, ("uBulletPos[" + StringUtilities::toString(i) + "]").asPointer()),
                            bullets[i].x,
                            bullets[i].y);
                glUniform1f(glGetUniformLocation(glProgram, ("uBulletActive[" + StringUtilities::toString(i) + "]").asPointer()), 1.0f);
            }
            else
            {
                glUniform2f(glGetUniformLocation(glProgram, ("uBulletPos[" + StringUtilities::toString(i) + "]").asPointer()), 0.0f, 0.0f);
                glUniform1f(glGetUniformLocation(glProgram, ("uBulletActive[" + StringUtilities::toString(i) + "]").asPointer()), 0.0f);
            }
        }

        // Particle uniforms
        for (int i = 0; i < MAX_PARTICLES; i++)
        {
            if (i < particles.getCount() && particles[i].active)
            {
                glUniform2f(glGetUniformLocation(glProgram, ("uParticlePos[" + StringUtilities::toString(i) + "]").asPointer()),
                            particles[i].x,
                            particles[i].y);
                glUniform1f(glGetUniformLocation(glProgram, ("uParticleLife[" + StringUtilities::toString(i) + "]").asPointer()),
                            particles[i].life / particles[i].maxLife);
            }
            else
            {
                glUniform2f(glGetUniformLocation(glProgram, ("uParticlePos[" + StringUtilities::toString(i) + "]").asPointer()), 0.0f, 0.0f);
                glUniform1f(glGetUniformLocation(glProgram, ("uParticleLife[" + StringUtilities::toString(i) + "]").asPointer()), 0.0f);
            }
        }

        glBindVertexArray(glVao);
        glDrawArrays(GL_TRIANGLES, 0, 6);

        glBindVertexArray(0);
        glUseProgram(0);
        glBindFramebuffer(GL_FRAMEBUFFER, prevFramebuffer);
        glViewport(prevViewport[0], prevViewport[1], prevViewport[2], prevViewport[3]);
    }
}
