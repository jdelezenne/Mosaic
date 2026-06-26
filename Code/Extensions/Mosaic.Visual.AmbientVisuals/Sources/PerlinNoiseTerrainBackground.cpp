#include "PerlinNoiseTerrainBackground.hpp"

#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/MathUtilities.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"

#include <algorithm>
#include <random>

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(PerlinNoiseTerrainBackgroundProvider)
    // Static permutation table initialization
    int PerlinNoiseTerrainBackground::permutation[PermutationSize * 2];
    bool PerlinNoiseTerrainBackground::permutationInitialized = false;

    bool PerlinNoiseTerrainBackground::initialize()
    {
        if (!permutationInitialized)
        {
            initializePermutation();
        }

        return true;
    }

    void PerlinNoiseTerrainBackground::finalize()
    {
        heightMap.removeAll();
        colorMap.removeAll();
    }

    void PerlinNoiseTerrainBackground::update(ImVec2 const& desiredSize)
    {
        double currentTime = ImGui::GetTime();
        float deltaTime = static_cast<float>(currentTime - lastUpdateTime);
        lastUpdateTime = currentTime;

        // Load settings from the UI
        updateSettingsFromExtension();

        animationTime += deltaTime * settings.timeSpeed;

        // Resize if needed
        if (currentSize.x != desiredSize.x || currentSize.y != desiredSize.y)
        {
            currentSize = desiredSize;

            // Resize heightmap grid
            heightMap.resize(settings.gridResolution);

            for (auto& row : heightMap)
            {
                row.resize(settings.gridResolution);
            }

            colorMap.resize(settings.gridResolution * settings.gridResolution);
        }

        generateHeightMap();
        generateColorMap();
    }

    void PerlinNoiseTerrainBackground::render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size)
    {
        if (heightMap.isEmpty())
        {
            return;
        }

        drawTerrain3D(drawList, origin, size);
    }

    void PerlinNoiseTerrainBackground::initializePermutation()
    {
        // Initialize with standard Perlin noise permutation
        Vector<int> p(PermutationSize);
        std::iota(p.begin(), p.end(), 0);

        // Shuffle with deterministic seed for consistency
        std::mt19937 rng(12345);
        std::shuffle(p.begin(), p.end(), rng);

        // Duplicate the permutation
        for (int i = 0; i < PermutationSize; ++i)
        {
            permutation[i] = p[i];
            permutation[i + PermutationSize] = p[i];
        }

        permutationInitialized = true;
    }

    float PerlinNoiseTerrainBackground::perlinNoise(float x, float y, float time) const
    {
        float result = 0.0f;
        float amplitude = 1.0f;
        float frequency = 1.0f;

        // Add time as third dimension for animation
        float z = time * 0.1f;

        for (int octave = 0; octave < settings.octaves; ++octave)
        {
            float sampleX = x * frequency;
            float sampleY = y * frequency;
            float sampleZ = z * frequency;

            // Calculate 2D Perlin noise with time component
            int xi = static_cast<int>(std::floor(sampleX)) & 255;
            int yi = static_cast<int>(std::floor(sampleY)) & 255;
            int zi = static_cast<int>(std::floor(sampleZ)) & 255;

            float xf = sampleX - std::floor(sampleX);
            float yf = sampleY - std::floor(sampleY);
            float zf = sampleZ - std::floor(sampleZ);

            float u = fade(xf);
            float v = fade(yf);
            float w = fade(zf);

            int a = permutation[xi] + yi;
            int aa = permutation[a] + zi;
            int ab = permutation[a + 1] + zi;
            int b = permutation[xi + 1] + yi;
            int ba = permutation[b] + zi;
            int bb = permutation[b + 1] + zi;

            float x1 = lerp(grad(permutation[aa], xf, yf), grad(permutation[ba], xf - 1, yf), u);
            float x2 = lerp(grad(permutation[ab], xf, yf - 1), grad(permutation[bb], xf - 1, yf - 1), u);
            float y1 = lerp(x1, x2, v);

            // Add slight Z-axis influence for time-based variation
            float timeInfluence = std::sin(sampleZ) * 0.1f;
            y1 += timeInfluence;

            result += y1 * amplitude;
            amplitude *= settings.persistence;
            frequency *= settings.lacunarity;
        }

        return result;
    }

    float PerlinNoiseTerrainBackground::fade(float t) const
    {
        return t * t * t * (t * (t * 6 - 15) + 10);
    }

    float PerlinNoiseTerrainBackground::lerp(float a, float b, float t) const
    {
        return a + t * (b - a);
    }

    float PerlinNoiseTerrainBackground::grad(int hash, float x, float y) const
    {
        int h = hash & 15;
        float u = h < 8 ? x : y;
        float v = h < 4 ? y : (h == 12 || h == 14 ? x : 0);
        return ((h & 1) == 0 ? u : -u) + ((h & 2) == 0 ? v : -v);
    }

    void PerlinNoiseTerrainBackground::generateHeightMap()
    {
        // Create infinite terrain by scrolling the noise sampling
        float scrollSpeed = 3.0f;  // Slower for better visual
        float scrollOffset = animationTime * scrollSpeed;

        for (int y = 0; y < settings.gridResolution; ++y)
        {
            for (int x = 0; x < settings.gridResolution; ++x)
            {
                // Multi-octave Perlin noise with scrolling
                float height = 0.0f;
                float amplitude = settings.heightScale;
                float frequency = 1.0f;

                for (int octave = 0; octave < settings.octaves; ++octave)
                {
                    float nx = static_cast<float>(x) * settings.noiseScale * frequency;
                    // Scroll the Y coordinate to create forward motion effect
                    float ny = (static_cast<float>(y) + scrollOffset) * settings.noiseScale * frequency;

                    height += perlinNoise(nx, ny, animationTime * settings.timeSpeed) * amplitude;

                    amplitude *= settings.persistence;
                    frequency *= settings.lacunarity;
                }

                heightMap[y][x] = height;
            }
        }
    }

    void PerlinNoiseTerrainBackground::generateColorMap()
    {
        for (int y = 0; y < settings.gridResolution; ++y)
        {
            for (int x = 0; x < settings.gridResolution; ++x)
            {
                float height = heightMap[y][x];
                int index = y * settings.gridResolution + x;
                colorMap[index] = getTerrainColor(height, animationTime);
            }
        }
    }

    ImU32 PerlinNoiseTerrainBackground::getTerrainColor(float height, float time) const
    {
        // Normalize height to [0, 1] range
        float normalizedHeight = (height / settings.heightScale + 1.0f) * 0.5f;
        normalizedHeight = std::clamp(normalizedHeight, 0.0f, 1.0f);

        // Add time-based color cycling
        float colorPhase = time * settings.colorGradientSpeed + normalizedHeight * Mosaic::MathUtilities::Pi;

        // Create terrain-like color gradient
        float r, g, b;
        if (normalizedHeight < 0.3f)
        {
            // Water/low areas - deep blue to cyan
            float t = normalizedHeight / 0.3f;
            r = lerp(0.0f, 0.0f, t) + std::sin(colorPhase) * 0.1f;
            g = lerp(0.2f, 0.6f, t) + std::cos(colorPhase) * 0.1f;
            b = lerp(0.6f, 0.9f, t) + std::sin(colorPhase + 1.0f) * 0.1f;
        }
        else if (normalizedHeight < 0.6f)
        {
            // Land areas - green to yellow
            float t = (normalizedHeight - 0.3f) / 0.3f;
            r = lerp(0.2f, 0.8f, t) + std::sin(colorPhase + 2.0f) * 0.1f;
            g = lerp(0.7f, 0.9f, t) + std::cos(colorPhase + 1.5f) * 0.1f;
            b = lerp(0.3f, 0.2f, t) + std::sin(colorPhase + 3.0f) * 0.1f;
        }
        else
        {
            // High areas - brown to white (mountains)
            float t = (normalizedHeight - 0.6f) / 0.4f;
            r = lerp(0.6f, 0.95f, t) + std::sin(colorPhase + 4.0f) * 0.05f;
            g = lerp(0.4f, 0.95f, t) + std::cos(colorPhase + 2.0f) * 0.05f;
            b = lerp(0.2f, 0.95f, t) + std::sin(colorPhase + 5.0f) * 0.05f;
        }

        // Clamp values
        r = std::clamp(r, 0.0f, 1.0f);
        g = std::clamp(g, 0.0f, 1.0f);
        b = std::clamp(b, 0.0f, 1.0f);

        return IM_COL32(
            static_cast<int>(r * 255),
            static_cast<int>(g * 255),
            static_cast<int>(b * 255),
            static_cast<int>(settings.wireframeAlpha * 255));
    }

    void PerlinNoiseTerrainBackground::drawTerrain3D(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size)
    {
        // Proper 3D wireframe terrain rendering
        for (int y = 0; y < settings.gridResolution - 1; ++y)
        {
            for (int x = 0; x < settings.gridResolution - 1; ++x)
            {
                Vector3 p1 = getWorldPosition(x, y);
                Vector3 p2 = getWorldPosition(x + 1, y);
                Vector3 p3 = getWorldPosition(x, y + 1);
                Vector3 p4 = getWorldPosition(x + 1, y + 1);

                Vector2 s1 = project3DToScreen(p1, size);
                Vector2 s2 = project3DToScreen(p2, size);
                Vector2 s3 = project3DToScreen(p3, size);
                Vector2 s4 = project3DToScreen(p4, size);

                // Skip if any point is behind camera or way off screen
                if (s1.x < -1000 || s2.x < -1000 || s3.x < -1000 || s4.x < -1000)
                    continue;

                ImU32 color1 = colorMap[y * settings.gridResolution + x];
                ImU32 color2 = colorMap[y * settings.gridResolution + (x + 1)];
                ImU32 color3 = colorMap[(y + 1) * settings.gridResolution + x];
                ImU32 color4 = colorMap[(y + 1) * settings.gridResolution + (x + 1)];

                ImVec2 screen1(origin.x + s1.x, origin.y + s1.y);
                ImVec2 screen2(origin.x + s2.x, origin.y + s2.y);
                ImVec2 screen3(origin.x + s3.x, origin.y + s3.y);
                ImVec2 screen4(origin.x + s4.x, origin.y + s4.y);

                if (settings.showFilled)
                {
                    // Draw filled triangles
                    drawList->AddTriangleFilled(screen1, screen2, screen3, color1);
                    drawList->AddTriangleFilled(screen2, screen3, screen4, color2);
                }

                if (settings.showWireframe)
                {
                    // Draw wireframe grid
                    drawList->AddLine(screen1, screen2, color1, 1.0f);
                    drawList->AddLine(screen1, screen3, color1, 1.0f);

                    // Only draw far edges to avoid double lines
                    if (x == settings.gridResolution - 2)
                        drawList->AddLine(screen2, screen4, color2, 1.0f);

                    if (y == settings.gridResolution - 2)
                        drawList->AddLine(screen3, screen4, color3, 1.0f);
                }
            }
        }
    }

    PerlinNoiseTerrainBackground::Vector3 PerlinNoiseTerrainBackground::getWorldPosition(int gridX, int gridY) const
    {
        float terrainSize = 200.0f;  // Much larger terrain coverage

        // Map grid to world coordinates - terrain is stationary, infinite via noise scrolling
        float x = (static_cast<float>(gridX) / (settings.gridResolution - 1) - 0.5f) * terrainSize;
        float z = (static_cast<float>(gridY) / (settings.gridResolution - 1) - 0.5f) * terrainSize;

        // Use the scrolling heightmap
        float height = heightMap[gridY][gridX];

        return Vector3(x, height, z);
    }

    PerlinNoiseTerrainBackground::Vector2 PerlinNoiseTerrainBackground::project3DToScreen(Vector3 const& worldPos, ImVec2 const& screenSize) const
    {
        // Fixed camera position - elevated and looking forward/down
        Vector3 camPos = Vector3(0.0f, settings.cameraY, 40.0f);  // Moved back for larger terrain view
        Vector3 relPos = Vector3(worldPos.x - camPos.x, worldPos.y - camPos.y, worldPos.z - camPos.z);

        // Apply camera tilt to look down at terrain
        float tiltAngle = settings.cameraAngleX;
        float cosTilt = std::cos(tiltAngle);
        float sinTilt = std::sin(tiltAngle);
        float finalX = relPos.x;
        float finalY = relPos.y * cosTilt - relPos.z * sinTilt;
        float finalZ = relPos.y * sinTilt + relPos.z * cosTilt;

        // Skip points behind camera
        if (finalZ >= 0.0f)  // Points in front of camera have negative Z in our coordinate system
            return Vector2(-10000, -10000);

        // Make Z positive for projection math
        finalZ = -finalZ;

        // Perspective projection with proper aspect ratio
        float aspect = screenSize.x / screenSize.y;
        float fovRad = Mosaic::MathUtilities::degreesToRadians(settings.fov);
        float scale = 1.0f / std::tan(fovRad * 0.5f);

        float projX = (finalX * scale) / (finalZ * aspect);
        float projY = (finalY * scale) / finalZ;

        // Map to screen coordinates
        float screenX = screenSize.x * 0.5f + projX * screenSize.x * 0.5f;
        float screenY = screenSize.y * 0.5f - projY * screenSize.y * 0.5f;

        return Vector2(screenX, screenY);
    }

    void PerlinNoiseTerrainBackground::updateSettingsFromExtension()
    {
        // Read render mode setting
        String renderMode = ExtensionSettings::get<String>("terrain.renderMode");

        if (renderMode == "wireframe")
        {
            settings.showWireframe = true;
            settings.showFilled = false;
        }
        else if (renderMode == "filled")
        {
            settings.showWireframe = false;
            settings.showFilled = true;
        }
        else if (renderMode == "both")
        {
            settings.showWireframe = true;
            settings.showFilled = true;
        }

        // Read other settings
        settings.wireframeAlpha = ExtensionSettings::get<float>("terrain.wireframeAlpha");
        settings.gridResolution = ExtensionSettings::get<int>("terrain.gridResolution");
        settings.heightScale = ExtensionSettings::get<float>("terrain.heightScale");
        settings.timeSpeed = ExtensionSettings::get<float>("terrain.timeSpeed");
        settings.colorGradientSpeed = ExtensionSettings::get<float>("terrain.colorGradientSpeed");
        settings.noiseScale = ExtensionSettings::get<float>("terrain.noiseScale");
        settings.cameraY = ExtensionSettings::get<float>("terrain.cameraHeight");
        settings.cameraAngleX = ExtensionSettings::get<float>("terrain.cameraAngle");
        settings.fov = ExtensionSettings::get<float>("terrain.fieldOfView");

        // Clamp values to reasonable ranges
        settings.gridResolution = std::clamp(settings.gridResolution, 16, 128);
        settings.wireframeAlpha = std::clamp(settings.wireframeAlpha, 0.0f, 1.0f);
        settings.heightScale = std::clamp(settings.heightScale, 5.0f, 50.0f);
        settings.timeSpeed = std::clamp(settings.timeSpeed, 0.0f, 2.0f);
        settings.colorGradientSpeed = std::clamp(settings.colorGradientSpeed, 0.0f, 3.0f);
        settings.noiseScale = std::clamp(settings.noiseScale, 0.01f, 0.2f);
        settings.cameraY = std::clamp(settings.cameraY, 5.0f, 50.0f);
        settings.cameraAngleX = std::clamp(settings.cameraAngleX, 0.0f, 1.57f);  // 0 to 90 degrees
        settings.fov = std::clamp(settings.fov, 30.0f, 120.0f);
    }
}
