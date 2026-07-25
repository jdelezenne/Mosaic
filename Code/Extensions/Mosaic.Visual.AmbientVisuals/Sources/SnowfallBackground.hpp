#pragma once

#include "AmbientVisualProvider.hpp"

#include "Mosaic/Core/Foundation.hpp"

#include <random>

namespace Mosaic
{
    struct Snowflake
    {
        ImVec2 position;
        ImVec2 velocity;
        float size;
        float rotation;        // Current rotation angle
        float rotationSpeed;   // How fast it rotates
        float life;            // 0.0 to 1.0 (1.0 = fully alive, 0.0 = dead)
        float drift;           // Horizontal drift amount
        float driftPhase;      // Phase for sine wave drift
        ImU32 color;           // Snowflake color (mostly white, some Christmas colors)
        bool isChristmasFlake; // Special Christmas-colored flakes
        float twinkle;         // Twinkling animation for special flakes
        float twinklePhase;    // Phase for twinkling animation
    };

    class SnowfallBackground : public AmbientVisual
    {
    public:
        SnowfallBackground() = default;
        ~SnowfallBackground() override = default;

        bool initialize() override;
        void finalize() override;
        void update(ImVec2 const& desiredSize) override;
        void render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size) override;

    private:
        struct Settings
        {
            int maxSnowflakes = 150;
            float spawnRate = 8.0f; // snowflakes per second
            float minSize = 2.0f;
            float maxSize = 8.0f;
            float fallSpeed = 25.0f;                 // base downward speed
            float driftStrength = 15.0f;             // horizontal drift amount
            float driftSpeed = 1.5f;                 // drift frequency
            float rotationSpeedMin = 0.5f;           // min rotation speed
            float rotationSpeedMax = 2.0f;           // max rotation speed
            float christmasFlakeProbability = 0.05f; // 5% chance for colored flakes
            float windStrength = 8.0f;               // gentle wind effect
        };

        Settings settings;
        Vector<Snowflake> snowflakes;
        std::mt19937 rng;
        std::uniform_real_distribution<float> floatDist{0.0f, 1.0f};

        ImVec2 currentSize;
        float lastTime = 0.0f;
        float spawnTimer = 0.0f;
        float globalWind = 0.0f;
        float windPhase = 0.0f;

        void spawnSnowflake();
        void updateSnowflake(Snowflake& flake, float deltaTime);
        void drawSnowflake(ImDrawList* drawList, const Snowflake& flake, ImVec2 const& origin);
        ImU32 generateSnowflakeColor(bool isChristmasFlake);
        bool isOutOfBounds(const Snowflake& flake, ImVec2 const& origin, ImVec2 const& size);
        void drawSnowflakeShape(ImDrawList* drawList, ImVec2 center, float size, float rotation, ImU32 color);
    };

    /// Provider for Snowfall workspace effect
    class SnowfallBackgroundProvider : public AmbientVisualProvider
    {
        MOSAIC_DERIVED_TYPE_INFO(SnowfallBackgroundProvider, AmbientVisualProvider)
        MOSAIC_TYPE_DISPLAY_NAME("Snowfall")

    public:
        SnowfallBackgroundProvider() = default;
        ~SnowfallBackgroundProvider() override = default;

        bool supportsForegroundMode() const override
        {
            return true;
        }

        std::unique_ptr<AmbientVisual> createEffect() override
        {
            return std::make_unique<SnowfallBackground>();
        }
    };
}
