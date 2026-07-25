#pragma once

#include "AmbientVisualProvider.hpp"

#include "Mosaic/Core/Foundation.hpp"

namespace Mosaic
{
    /// Plasma Effect background
    /// Classic demoscene plasma effect with sine wave interference patterns
    class PlasmaEffectBackground final : public AmbientVisual
    {
    public:
        PlasmaEffectBackground() = default;
        ~PlasmaEffectBackground() override = default;

        // AmbientVisual implementation
        bool initialize() override;
        void finalize() override;
        void update(ImVec2 const& desiredSize) override;
        void render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size) override;

    private:
        struct Settings
        {
            // Animation settings
            float timeScale = 1.0f;
            float colorCycleSpeed = 2.0f;

            // Plasma wave parameters - redesigned for dramatic interference
            float frequency1 = 2.0f; // Much higher frequencies for visible patterns
            float frequency2 = 1.5f;
            float frequency3 = 1.8f;
            float frequency4 = 2.3f;

            float amplitude1 = 1.0f; // Wave amplitudes
            float amplitude2 = 0.9f; // More similar amplitudes for better mixing
            float amplitude3 = 0.7f;
            float amplitude4 = 0.8f;

            // Phase offsets for animation - faster for more dynamic patterns
            float phaseSpeed1 = 2.0f;
            float phaseSpeed2 = 1.6f;
            float phaseSpeed3 = 2.4f;
            float phaseSpeed4 = 1.8f;

            // Rendering settings
            int renderWidth = 80; // Lower resolution for more pixelated classic look
            int renderHeight = 60;
            bool smoothInterpolation = false; // Keep pixelated for authentic plasma look

            // Color palette settings
            float paletteOffset = 0.0f;
            float paletteScale = 1.0f;
            bool useCustomPalette = false;

            // Advanced effects
            bool enableDistortion = true;
            float distortionAmount = 0.1f;
            bool enableTurbulence = true;
            float turbulenceScale = 0.02f;

            // Performance settings
            bool useLookupTable = true; // Pre-compute sine values for performance
        };

        Settings settings;
        ImVec2 currentSize;
        float animationTime = 0.0f;
        double lastUpdateTime = 0.0;

        // Plasma computation data
        Vector<float> plasmaBuffer;
        Vector<ImU32> colorBuffer;
        int plasmaWidth = 0;
        int plasmaHeight = 0;

        // Sine lookup table for performance
        static constexpr int SineLookupSize = 1024;
        Vector<float> sineLookupTable;
        bool lookupTableInitialized = false;

        // Color palette
        Vector<ImU32> colorPalette;
        static constexpr int PaletteSize = 256;

        void initializeLookupTable();
        void initializeColorPalette();
        void resizePlasmaBuffer(ImVec2 const& size);

        void computePlasma();
        void generateColors();

        // Plasma computation functions
        float fastSin(float x) const;
        float computePlasmaValue(float x, float y, float time) const;
        float addTurbulence(float x, float y, float plasmaValue, float time) const;

        // Color functions
        ImU32 getPlasmaColor(float value, float time) const;
        ImU32 interpolateColor(ImU32 color1, ImU32 color2, float t) const;
        ImU32 createRainbowColor(float t) const;
        ImU32 createFireColor(float t) const;
        ImU32 createOceanColor(float t) const;
        ImU32 createSpaceColor(float t) const;

        void drawPlasma(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size);
        void drawPlasmaSmooth(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size);
        void drawPlasmaPixelated(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size);

        // Utility functions
        float normalize(float value) const;
        int wrapIndex(int index, int size) const;
    };

    /// Provider for Plasma Effect workspace effect
    class PlasmaEffectBackgroundProvider final : public AmbientVisualProvider
    {
        MOSAIC_DERIVED_TYPE_INFO(PlasmaEffectBackgroundProvider, AmbientVisualProvider)
        MOSAIC_TYPE_DISPLAY_NAME("Plasma Effect")

    public:
        PlasmaEffectBackgroundProvider() = default;
        ~PlasmaEffectBackgroundProvider() override = default;

        std::unique_ptr<AmbientVisual> createEffect() override
        {
            return std::make_unique<PlasmaEffectBackground>();
        }
    };
}
