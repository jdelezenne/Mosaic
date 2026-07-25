#pragma once

#include "AmbientVisualProvider.hpp"

#include "Mosaic/Core/Foundation.hpp"

#include <random>

namespace Mosaic
{
    /// CRT Static background effect
    /// Creates animated TV static with scanlines and interference patterns
    class CRTStaticBackground final : public AmbientVisual
    {
    public:
        CRTStaticBackground() = default;
        ~CRTStaticBackground() override = default;

        // AmbientVisual implementation
        bool initialize() override;
        void finalize() override;
        void update(ImVec2 const& desiredSize) override;
        void render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size) override;

    private:
        struct Settings
        {
            // Static settings
            float staticIntensity = 0.8f;
            float staticSpeed = 30.0f; // Updates per second
            int pixelSize = 2;         // Size of static pixels

            // Scanline settings
            bool showScanlines = true;
            float scanlineAlpha = 0.3f;
            float scanlineThickness = 1.0f;
            float scanlineSpacing = 4.0f;
            float scanlineSpeed = 60.0f; // Pixels per second

            // Interference patterns
            bool showInterference = true;
            float interferenceAlpha = 0.4f;
            float interferenceFrequency = 8.0f; // Waves per screen
            float interferenceSpeed = 2.0f;     // Cycles per second

            // Rolling/distortion effects
            bool showRolling = true;
            float rollingSpeed = 0.5f;     // Rolls per second
            float rollingIntensity = 3.0f; // Pixel offset

            // Color/brightness variations
            float brightnessFlicker = 0.1f; // Random brightness variation
            float contrastBoost = 1.2f;
            ImU32 staticColorTint = IM_COL32(200, 200, 255, 255); // Slight blue tint

            // Bad signal effects
            bool showBadSignal = true;
            float badSignalProbability = 0.02f; // Per frame chance
            float badSignalDuration = 0.2f;     // Seconds

            // Snow effect
            bool showSnow = true;
            float snowDensity = 0.15f;
            float snowSpeed = 100.0f; // Pixels per second
        };

        Settings settings;
        ImVec2 currentSize;
        float animationTime = 0.0f;
        double lastUpdateTime = 0.0;
        float lastStaticUpdate = 0.0f;
        float scanlineOffset = 0.0f;
        float badSignalTimer = 0.0f;
        bool inBadSignalMode = false;

        // Static noise data
        Vector<float> staticNoise;
        int staticWidth = 0;
        int staticHeight = 0;

        // Random number generation
        std::mt19937 rng;
        std::uniform_real_distribution<float> floatDist{0.0f, 1.0f};
        std::normal_distribution<float> normalDist{0.0f, 1.0f};

        // Snow particles
        struct SnowParticle
        {
            ImVec2 position;
            float velocity;
            float size;
            float alpha;
        };
        Vector<SnowParticle> snowParticles;

        void updateStaticNoise();
        void updateScanlines(float deltaTime);
        void updateBadSignal(float deltaTime);
        void updateSnow(float deltaTime);

        void generateStaticNoise();
        void drawStatic(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size);
        void drawScanlines(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size);
        void drawInterference(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size);
        void drawRolling(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size);
        void drawSnow(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size);

        float getInterferenceValue(float x, float y, float time) const;
        float getRollingOffset(float y, float time) const;
        ImU32 modulateColor(ImU32 baseColor, float brightness, float contrast) const;

        void resizeStaticBuffer(ImVec2 const& size);
        void initializeSnowParticles(ImVec2 const& size);
    };

    /// Provider for CRT Static workspace effect
    class CRTStaticBackgroundProvider final : public AmbientVisualProvider
    {
        MOSAIC_DERIVED_TYPE_INFO(CRTStaticBackgroundProvider, AmbientVisualProvider)
        MOSAIC_TYPE_DISPLAY_NAME("CRT Static")

    public:
        CRTStaticBackgroundProvider() = default;
        ~CRTStaticBackgroundProvider() override = default;

        std::unique_ptr<AmbientVisual> createEffect() override
        {
            return std::make_unique<CRTStaticBackground>();
        }
    };
}
