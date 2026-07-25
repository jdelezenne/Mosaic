#pragma once

#include "AmbientVisualProvider.hpp"

#include "Mosaic/Core/Foundation.hpp"

#include <random>

namespace Mosaic
{
    struct Bird
    {
        ImVec2 position;
        ImVec2 velocity;
        float wingPhase; // For wing flapping animation
        float size;      // Scale factor
        float maxSpeed;  // Individual speed limit
        bool isSolo;     // Solo birds don't follow flock rules
        float soloTimer; // Time remaining as solo bird
        ImU32 color;     // Bird silhouette color
        float life;      // For fade-in effect
    };

    class FlockingBirdsBackground : public AmbientVisual
    {
    public:
        FlockingBirdsBackground() = default;
        ~FlockingBirdsBackground() override = default;

        // AmbientVisual implementation
        bool initialize() override;
        void finalize() override;
        void update(ImVec2 const& desiredSize) override;
        void render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size) override;

    private:
        struct Settings
        {
            int maxBirds = 15;
            float spawnRate = 3.0f; // birds per second
            float minSize = 6.0f;
            float maxSize = 12.0f;
            float maxSpeed = 50.0f;
            float maxForce = 1.0f; // Maximum steering force

            // Flocking behavior weights
            float separationWeight = 1.5f;
            float alignmentWeight = 1.0f;
            float cohesionWeight = 1.0f;
            float edgeAvoidanceWeight = 2.0f;

            // Flocking distances
            float separationRadius = 25.0f;
            float alignmentRadius = 50.0f;
            float cohesionRadius = 50.0f;
            float edgeAvoidanceDistance = 80.0f;

            // Solo bird behavior
            float soloProbability = 0.2f; // Chance of spawning solo
            float soloMinDuration = 3.0f;
            float soloMaxDuration = 8.0f;
        };

        Settings settings;
        Vector<Bird> flock;
        std::mt19937 rng;
        std::uniform_real_distribution<float> floatDist{0.0f, 1.0f};

        ImVec2 currentSize;
        float lastTime = 0.0f;
        float spawnTimer = 0.0f;

        void spawnBird();
        void updateBird(Bird& bird, float deltaTime);
        void drawBird(ImDrawList* drawList, const Bird& bird);

        // Flocking algorithm (boids) implementation
        ImVec2 separation(const Bird& bird);
        ImVec2 alignment(const Bird& bird);
        ImVec2 cohesion(const Bird& bird);
        ImVec2 edgeAvoidance(const Bird& bird);

        // Helper functions
        Vector<const Bird*> getNeighbors(const Bird& bird, float radius);
        ImVec2 limitMagnitude(ImVec2 vector, float maxMag);
        float distance(ImVec2 a, ImVec2 b);
        float magnitude(ImVec2 vector);
        ImVec2 normalize(ImVec2 vector);

        ImU32 generateBirdColor();
        bool isOutOfBounds(const Bird& bird, ImVec2 const& origin, ImVec2 const& size);
    };

    /// Provider for Flocking Birds workspace effect
    class FlockingBirdsBackgroundProvider : public AmbientVisualProvider
    {
        MOSAIC_DERIVED_TYPE_INFO(FlockingBirdsBackgroundProvider, AmbientVisualProvider)
        MOSAIC_TYPE_DISPLAY_NAME("Flocking Birds")

    public:
        FlockingBirdsBackgroundProvider() = default;
        ~FlockingBirdsBackgroundProvider() override = default;

        bool supportsForegroundMode() const override
        {
            return true;
        }

        std::unique_ptr<AmbientVisual> createEffect() override
        {
            return std::make_unique<FlockingBirdsBackground>();
        }
    };
}
