#pragma once

#include "AmbientVisualProvider.hpp"

#include "Mosaic/Core/Foundation.hpp"

#include <random>

namespace Mosaic
{
    /// @brief GPU-style particle starfield background effect inspired by threejs demos
    /// Creates an animated tunnel of stars moving in one direction with fog effects
    class StarfieldBackground : public AmbientVisual
    {
    private:
        struct Particle
        {
            float x, y, z;    // 3D position
            float brightness; // Current brightness (0-1)
            bool active;      // Whether particle is visible
        };

        Vector<Particle> particles;
        std::mt19937 rng{std::random_device{}()};

        float animationTime = 0.0f;
        double lastUpdateTime = 0.0;
        ImVec2 lastSize{0, 0};
        ImVec2 centerPoint{0, 0};

        // Configuration (will be loaded from settings)
        int particleCount = 8000;
        float spawnRadius = 80.0f;
        float movementSpeed = 5.0f;
        bool fogEnabled = true;
        String direction = "forward";

    public:
        StarfieldBackground() = default;
        ~StarfieldBackground() override = default;

        bool initialize() override;
        void finalize() override;
        void update(ImVec2 const& desiredSize) override;
        void render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size) override;

    private:
        void generateParticles(ImVec2 const& size);
        void updateParticles(float deltaTime, ImVec2 const& size);
        void resetParticle(Particle& particle);

        // 3D to 2D projection helpers
        ImVec2 projectParticle(const Particle& particle, ImVec2 const& size) const;
        float calculateParticleSize(const Particle& particle) const;
        float calculateParticleBrightness(const Particle& particle) const;
        ImU32 getParticleColor(float brightness) const;

        // Modulo wrapping for infinite effect
        void wrapParticlePosition(Particle& particle);

        // Prevent particles from sitting exactly at the projection center
        void nudgeIfNearCenter(Particle& particle);
    };

    /// Provider for Starfield workspace effect
    class StarfieldBackgroundProvider : public AmbientVisualProvider
    {
        MOSAIC_DERIVED_TYPE_INFO(StarfieldBackgroundProvider, AmbientVisualProvider)
        MOSAIC_TYPE_DISPLAY_NAME("Starfield")

    public:
        StarfieldBackgroundProvider() = default;
        ~StarfieldBackgroundProvider() override = default;

        bool supportsForegroundMode() const override
        {
            return true;
        }

        std::unique_ptr<AmbientVisual> createEffect() override
        {
            return std::make_unique<StarfieldBackground>();
        }
    };
}
