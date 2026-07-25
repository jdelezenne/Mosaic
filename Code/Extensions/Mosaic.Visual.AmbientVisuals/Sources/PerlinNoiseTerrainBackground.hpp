#pragma once

#include "AmbientVisualProvider.hpp"

#include "Mosaic/Core/Foundation.hpp"

namespace Mosaic
{
    /// Perlin noise-based 3D terrain background effect
    /// Creates rolling 3D terrain with perspective projection that shifts and morphs continuously
    class PerlinNoiseTerrainBackground final : public AmbientVisual
    {
    public:
        PerlinNoiseTerrainBackground() = default;
        ~PerlinNoiseTerrainBackground() override = default;

        // AmbientVisual implementation
        bool initialize() override;
        void finalize() override;
        void update(ImVec2 const& desiredSize) override;
        void render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size) override;

    private:
        struct Settings
        {
            int gridResolution = 64;         // Grid density for terrain mesh
            float noiseScale = 0.08f;        // Scale of Perlin noise
            float timeSpeed = 0.3f;          // Animation speed
            float heightScale = 15.0f;       // Vertical scaling of terrain
            float colorGradientSpeed = 1.0f; // Color cycling speed

            // 3D Camera settings
            float cameraX = 0.0f;      // Camera X position
            float cameraY = 20.0f;     // Camera height above terrain
            float cameraZ = -30.0f;    // Camera Z position (behind terrain)
            float cameraAngleX = 0.3f; // Camera tilt (look down more to see terrain)
            float cameraAngleY = 0.0f; // Camera rotation
            float fov = 60.0f;         // Field of view in degrees
            float nearPlane = 0.1f;    // Near clipping plane
            float farPlane = 100.0f;   // Far clipping plane

            // Terrain appearance
            float wireframeAlpha = 0.9f;
            bool showWireframe = true;
            bool showFilled = false;  // Wireframe looks better for this effect
            int octaves = 4;          // Perlin noise octaves
            float persistence = 0.5f; // Amplitude multiplier per octave
            float lacunarity = 2.0f;  // Frequency multiplier per octave
        };

        Settings settings;
        ImVec2 currentSize;
        float animationTime = 0.0f;
        double lastUpdateTime = 0.0;

        // Terrain data
        Vector<Vector<float>> heightMap;
        Vector<ImU32> colorMap;

        // Perlin noise implementation
        float perlinNoise(float x, float y, float time) const;
        float fade(float t) const;
        float lerp(float a, float b, float t) const;
        float grad(int hash, float x, float y) const;

        struct Vector3
        {
            float x, y, z;
            Vector3(float x = 0, float y = 0, float z = 0)
                : x(x)
                , y(y)
                , z(z)
            {
            }
        };

        struct Vector2
        {
            float x, y;
            Vector2(float x = 0, float y = 0)
                : x(x)
                , y(y)
            {
            }
        };

        void generateHeightMap();
        void generateColorMap();
        void drawTerrain3D(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size);
        ImU32 getTerrainColor(float height, float time) const;

        // 3D math functions - properly implemented this time
        Vector2 project3DToScreen(Vector3 const& worldPos, ImVec2 const& screenSize) const;
        Vector3 getWorldPosition(int gridX, int gridY) const;
        Vector3 transformPoint(Vector3 const& point) const;

        // Matrix operations (simplified)
        void createProjectionMatrix(float* matrix, float fov, float aspect, float nearPlane, float farPlane) const;
        void createViewMatrix(float* matrix) const;
        void multiplyMatrix4x4(float const* a, float const* b, float* result) const;
        Vector3 transformVector(float const* matrix, Vector3 const& vector) const;

        // Noise permutation table
        static constexpr int PermutationSize = 256;
        static int permutation[PermutationSize * 2];
        static bool permutationInitialized;
        void initializePermutation();

        // Settings management
        void updateSettingsFromExtension();
    };

    /// Provider for Perlin Noise Terrain workspace effect
    class PerlinNoiseTerrainBackgroundProvider final : public AmbientVisualProvider
    {
        MOSAIC_DERIVED_TYPE_INFO(PerlinNoiseTerrainBackgroundProvider, AmbientVisualProvider)
        MOSAIC_TYPE_DISPLAY_NAME("Perlin Noise Terrain")

    public:
        PerlinNoiseTerrainBackgroundProvider() = default;
        ~PerlinNoiseTerrainBackgroundProvider() override = default;

        std::unique_ptr<AmbientVisual> createEffect() override
        {
            return std::make_unique<PerlinNoiseTerrainBackground>();
        }
    };
}
