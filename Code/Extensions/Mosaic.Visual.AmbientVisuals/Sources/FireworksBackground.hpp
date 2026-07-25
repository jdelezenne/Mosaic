#pragma once

#include "AmbientVisualProvider.hpp"

#include "Mosaic/Core/Foundation.hpp"

#include <random>

namespace Mosaic
{
    enum class FireworkType
    {
        Circular,      // Classic circular burst
        Star,          // Star-shaped burst
        Heart,         // Heart-shaped burst
        Willow,        // Drooping willow effect
        Chrysanthemum, // Dense flower-like burst
        Ring,          // Ring/donut shape
        Fountain       // Fountain-like spray
    };

    struct Particle
    {
        ImVec2 position;
        ImVec2 velocity;
        ImVec2 acceleration;
        ImU32 color;
        float life;    // 0.0 to 1.0 (1.0 = just born, 0.0 = dead)
        float maxLife; // Total lifetime
        float size;
        float brightness; // For sparkle effect
        float twinkle;    // Twinkling phase
        bool isSparkle;   // Is this a trailing sparkle
    };

    struct Firework
    {
        ImVec2 launchPos;           // Launch position
        ImVec2 targetPos;           // Where it will explode
        ImVec2 currentPos;          // Current position during flight
        ImVec2 velocity;            // Launch velocity
        float flightTime;           // Time since launch
        float maxFlightTime;        // Time to reach target
        FireworkType type;          // Type of explosion
        ImU32 primaryColor;         // Main color
        ImU32 secondaryColor;       // Secondary color for variety
        bool hasExploded;           // Has it exploded yet?
        bool isDead;                // Should be removed
        Vector<Particle> particles; // Explosion particles
    };

    class FireworksBackground : public AmbientVisual
    {
    public:
        FireworksBackground() = default;
        ~FireworksBackground() override = default;

        // AmbientVisual implementation
        bool initialize() override;
        void finalize() override;
        void update(ImVec2 const& desiredSize) override;
        void render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size) override;

    private:
        struct Settings
        {
            float launchRate = 1.0f;       // Fireworks per second
            float minFlightTime = 1.0f;    // Minimum flight time
            float maxFlightTime = 3.0f;    // Maximum flight time
            float particleCount = 80.0f;   // Particles per explosion
            float particleLife = 3.0f;     // Particle lifetime
            float gravity = 150.0f;        // Downward acceleration
            float airResistance = 0.98f;   // Drag coefficient
            float sparkleChance = 0.3f;    // Chance for trailing sparkles
            float explosionSpeed = 120.0f; // Initial particle speed
            float trailFade = 0.95f;       // Trail fading speed
        };

        Settings settings;
        Vector<Firework> fireworks;
        std::mt19937 rng;
        std::uniform_real_distribution<float> floatDist{0.0f, 1.0f};

        ImVec2 currentSize;
        float lastTime = 0.0f;
        float launchTimer = 0.0f;

        void launchFirework();
        void updateFirework(Firework& firework, float deltaTime);
        void explodeFirework(Firework& firework);
        void createExplosionParticles(Firework& firework);
        void updateParticle(Particle& particle, float deltaTime);
        void renderFirework(ImDrawList* drawList, const Firework& firework, ImVec2 const& origin);
        void renderParticle(ImDrawList* drawList, const Particle& particle, ImVec2 const& origin);

        FireworkType getRandomFireworkType();
        ImU32 getRandomColor();
        ImU32 getThemeAccentColor();
        ImVec2 getFireworkPattern(FireworkType type, float angle, int particleIndex, int totalParticles);
        void createSparkleTrail(const Particle& particle);
    };

    /// Provider for Fireworks workspace effect
    class FireworksBackgroundProvider : public AmbientVisualProvider
    {
        MOSAIC_DERIVED_TYPE_INFO(FireworksBackgroundProvider, AmbientVisualProvider)
        MOSAIC_TYPE_DISPLAY_NAME("Fireworks")

    public:
        FireworksBackgroundProvider() = default;
        ~FireworksBackgroundProvider() override = default;

        bool supportsForegroundMode() const override
        {
            return true;
        }

        std::unique_ptr<AmbientVisual> createEffect() override
        {
            return std::make_unique<FireworksBackground>();
        }
    };
}
