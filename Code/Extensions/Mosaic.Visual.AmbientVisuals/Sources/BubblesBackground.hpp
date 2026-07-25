#pragma once

#include "AmbientVisualProvider.hpp"

#include "Mosaic/Core/Foundation.hpp"

#include <random>

namespace Mosaic
{
    struct Bubble
    {
        ImVec2 position;
        ImVec2 velocity;
        float radius;
        float life;         // 0.0 to 1.0 (1.0 = fully alive, 0.0 = dead)
        float wobble;       // Sine wave phase for natural movement
        float wobbleOffset; // Random offset for variety
        bool popping;       // Popping animation state
        float popPhase;     // 0.0 to 1.0 for pop animation
        ImU32 color;        // Bubble tint color
    };

    class BubblesBackground : public AmbientVisual
    {
    public:
        BubblesBackground() = default;
        ~BubblesBackground() override = default;

        // AmbientVisual implementation
        bool initialize() override;
        void finalize() override;
        void update(ImVec2 const& desiredSize) override;
        void render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size) override;

    private:
        struct Settings
        {
            int maxBubbles = 25;
            float spawnRate = 2.0f; // bubbles per second
            float minRadius = 3.0f;
            float maxRadius = 12.0f;
            float buoyancy = 30.0f;        // upward force
            float airResistance = 0.8f;    // drag coefficient
            float wobbleStrength = 0.5f;   // horizontal wobble amount
            float wobbleSpeed = 2.0f;      // wobble frequency
            float popProbability = 0.001f; // chance per frame
            float gravityEffect = 5.0f;    // slight downward pull
        };

        Settings settings;
        Vector<Bubble> bubbles;
        std::mt19937 rng;
        std::uniform_real_distribution<float> floatDist{0.0f, 1.0f};

        ImVec2 currentSize;
        float lastTime = 0.0f;
        float spawnTimer = 0.0f;

        void spawnBubble();
        void updateBubble(Bubble& bubble, float deltaTime);
        void drawBubble(ImDrawList* drawList, const Bubble& bubble);
        ImU32 generateBubbleColor();
        bool isOutOfBounds(const Bubble& bubble, ImVec2 const& size);
    };

    /// Provider for Bubbles workspace effect
    class BubblesBackgroundProvider : public AmbientVisualProvider
    {
        MOSAIC_DERIVED_TYPE_INFO(BubblesBackgroundProvider, AmbientVisualProvider)
        MOSAIC_TYPE_DISPLAY_NAME("Bubbles")

    public:
        BubblesBackgroundProvider() = default;
        ~BubblesBackgroundProvider() override = default;

        bool supportsForegroundMode() const override
        {
            return true;
        }

        std::unique_ptr<AmbientVisual> createEffect() override
        {
            return std::make_unique<BubblesBackground>();
        }
    };
}
