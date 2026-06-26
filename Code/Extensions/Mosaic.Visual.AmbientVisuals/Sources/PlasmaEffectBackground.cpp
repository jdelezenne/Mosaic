#include "PlasmaEffectBackground.hpp"

#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/MathUtilities.hpp"

#include <algorithm>

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(PlasmaEffectBackgroundProvider)
    bool PlasmaEffectBackground::initialize()
    {
        MOSAIC_LOG_DEBUG("PlasmaEffectBackground", "Initializing plasma effect");

        initializeLookupTable();
        initializeColorPalette();

        return true;
    }

    void PlasmaEffectBackground::finalize()
    {
        MOSAIC_LOG_DEBUG("PlasmaEffectBackground", "Finalizing plasma effect");

        plasmaBuffer.removeAll();
        colorBuffer.removeAll();
        sineLookupTable.removeAll();
        colorPalette.removeAll();
    }

    void PlasmaEffectBackground::update(ImVec2 const& desiredSize)
    {
        double currentTime = ImGui::GetTime();
        float deltaTime = static_cast<float>(currentTime - lastUpdateTime);
        lastUpdateTime = currentTime;

        animationTime += deltaTime * settings.timeScale;

        // Resize plasma buffer if needed
        if (currentSize.x != desiredSize.x || currentSize.y != desiredSize.y)
        {
            currentSize = desiredSize;
            resizePlasmaBuffer(desiredSize);
        }

        // Compute plasma values
        computePlasma();

        // Generate colors from plasma values
        generateColors();
    }

    void PlasmaEffectBackground::render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size)
    {
        if (plasmaBuffer.isEmpty() || colorBuffer.isEmpty())
        {
            return;
        }

        if (settings.smoothInterpolation)
        {
            drawPlasmaSmooth(drawList, origin, size);
        }
        else
        {
            drawPlasmaPixelated(drawList, origin, size);
        }
    }

    void PlasmaEffectBackground::initializeLookupTable()
    {
        if (lookupTableInitialized)
        {
            return;
        }

        sineLookupTable.resize(SineLookupSize);

        for (int i = 0; i < SineLookupSize; ++i)
        {
            float angle = (static_cast<float>(i) / SineLookupSize) * Mosaic::MathUtilities::Tau;
            sineLookupTable[i] = std::sin(angle);
        }

        lookupTableInitialized = true;
        MOSAIC_LOG_DEBUG("PlasmaEffectBackground", "Sine lookup table initialized with {} entries", SineLookupSize);
    }

    void PlasmaEffectBackground::initializeColorPalette()
    {
        colorPalette.resize(PaletteSize);

        for (int i = 0; i < PaletteSize; ++i)
        {
            float t = static_cast<float>(i) / (PaletteSize - 1);
            colorPalette[i] = createRainbowColor(t);
        }

        MOSAIC_LOG_DEBUG("PlasmaEffectBackground", "Color palette initialized with {} colors", PaletteSize);
    }

    void PlasmaEffectBackground::resizePlasmaBuffer(ImVec2 const& size)
    {
        // Calculate optimal resolution based on size
        float aspect = size.x / size.y;
        plasmaWidth = settings.renderWidth;
        plasmaHeight = static_cast<int>(settings.renderWidth / aspect);

        // Clamp for performance
        plasmaWidth = std::clamp(plasmaWidth, 32, 320);
        plasmaHeight = std::clamp(plasmaHeight, 24, 240);

        plasmaBuffer.resize(plasmaWidth * plasmaHeight);
        colorBuffer.resize(plasmaWidth * plasmaHeight);

        MOSAIC_LOG_DEBUG("PlasmaEffectBackground", "Plasma buffer resized to {}x{}", plasmaWidth, plasmaHeight);
    }

    void PlasmaEffectBackground::computePlasma()
    {
        for (int y = 0; y < plasmaHeight; ++y)
        {
            for (int x = 0; x < plasmaWidth; ++x)
            {
                // Normalize coordinates to [0, 1]
                float normalizedX = static_cast<float>(x) / plasmaWidth;
                float normalizedY = static_cast<float>(y) / plasmaHeight;

                // Compute plasma value
                float plasmaValue = computePlasmaValue(normalizedX, normalizedY, animationTime);

                // Add turbulence if enabled
                if (settings.enableTurbulence)
                {
                    plasmaValue = addTurbulence(normalizedX, normalizedY, plasmaValue, animationTime);
                }

                // Add distortion if enabled
                if (settings.enableDistortion)
                {
                    float distortionX = fastSin(normalizedY * 10.0f + animationTime * 0.5f) * settings.distortionAmount;
                    float distortionY = fastSin(normalizedX * 8.0f + animationTime * 0.7f) * settings.distortionAmount;

                    float distortedX = normalizedX + distortionX;
                    float distortedY = normalizedY + distortionY;

                    plasmaValue += computePlasmaValue(distortedX, distortedY, animationTime) * 0.3f;
                }

                // Normalize and store
                plasmaBuffer[y * plasmaWidth + x] = normalize(plasmaValue);
            }
        }
    }

    void PlasmaEffectBackground::generateColors()
    {
        for (int i = 0; i < plasmaWidth * plasmaHeight; ++i)
        {
            float plasmaValue = plasmaBuffer[i];
            colorBuffer[i] = getPlasmaColor(plasmaValue, animationTime);
        }
    }

    float PlasmaEffectBackground::fastSin(float x) const
    {
        if (settings.useLookupTable && lookupTableInitialized)
        {
            // Wrap angle to [0, 2π] range
            while (x < 0.0f)
                x += Mosaic::MathUtilities::Tau;
            while (x >= Mosaic::MathUtilities::Tau)
                x -= Mosaic::MathUtilities::Tau;

            // Map to lookup table index
            float indexFloat = (x / Mosaic::MathUtilities::Tau) * SineLookupSize;
            int index = static_cast<int>(indexFloat);
            index = wrapIndex(index, SineLookupSize);

            // Linear interpolation for smoother results
            if (index < SineLookupSize - 1)
            {
                float fraction = indexFloat - index;
                return sineLookupTable[index] * (1.0f - fraction) + sineLookupTable[index + 1] * fraction;
            }
            else
            {
                return sineLookupTable[index];
            }
        }
        else
        {
            return std::sin(x);
        }
    }

    float PlasmaEffectBackground::computePlasmaValue(float x, float y, float time) const
    {
        // Classic plasma computation with much more dramatic wave interference
        float value = 0.0f;

        // Scale coordinates for more visible patterns
        float scaledX = x * 8.0f;  // Much higher frequency
        float scaledY = y * 8.0f;

        // Wave 1: Fast horizontal ripples
        value += settings.amplitude1 * fastSin(scaledY + time * settings.phaseSpeed1 * 3.0f);

        // Wave 2: Fast vertical ripples
        value += settings.amplitude2 * fastSin(scaledX + time * settings.phaseSpeed2 * 2.5f);

        // Wave 3: Diagonal interference
        value += settings.amplitude3 * fastSin((scaledX + scaledY) * 0.7f + time * settings.phaseSpeed3 * 2.0f);

        // Wave 4: Counter-diagonal
        value += settings.amplitude4 * fastSin((scaledX - scaledY) * 0.5f + time * settings.phaseSpeed4 * 1.8f);

        // Wave 5: Circular ripples from moving center
        float centerX = 0.5f + 0.3f * fastSin(time * 0.7f);
        float centerY = 0.5f + 0.3f * fastSin(time * 0.9f);
        float distance = std::sqrt((x - centerX) * (x - centerX) + (y - centerY) * (y - centerY));
        value += 0.8f * fastSin(distance * 15.0f + time * 3.0f);

        // Wave 6: Second circular ripples for interference
        float center2X = 0.5f + 0.25f * fastSin(time * 0.5f + 1.0f);
        float center2Y = 0.5f + 0.25f * fastSin(time * 0.6f + 2.0f);
        float distance2 = std::sqrt((x - center2X) * (x - center2X) + (y - center2Y) * (y - center2Y));
        value += 0.6f * fastSin(distance2 * 12.0f + time * 2.5f);

        return value;
    }

    float PlasmaEffectBackground::addTurbulence(float x, float y, float plasmaValue, float time) const
    {
        // Add some noise/turbulence using additional sine waves
        float turbulence = 0.0f;

        turbulence += 0.3f * fastSin(x * 50.0f + time * 2.0f);
        turbulence += 0.2f * fastSin(y * 70.0f + time * 1.5f);
        turbulence += 0.1f * fastSin((x + y) * 90.0f + time * 2.5f);

        return plasmaValue + turbulence * settings.turbulenceScale;
    }

    ImU32 PlasmaEffectBackground::getPlasmaColor(float value, float time) const
    {
        if (settings.useCustomPalette)
        {
            // Use the pre-computed color palette
            float paletteIndex = (value + settings.paletteOffset + time * settings.colorCycleSpeed) * settings.paletteScale;
            paletteIndex = paletteIndex - std::floor(paletteIndex);  // Wrap to [0, 1]

            int index = static_cast<int>(paletteIndex * (PaletteSize - 1));
            index = wrapIndex(index, PaletteSize);

            return colorPalette[index];
        }
        else
        {
            // Classic plasma coloring with cycling rainbow spectrum
            float colorPhase = value * 4.0f + time * settings.colorCycleSpeed;

            // Create flowing rainbow colors
            float r = 0.5f + 0.5f * fastSin(colorPhase);
            float g = 0.5f + 0.5f * fastSin(colorPhase + 2.094f);  // 120 degrees
            float b = 0.5f + 0.5f * fastSin(colorPhase + 4.188f);  // 240 degrees

            // Add secondary color waves for more complexity
            r += 0.2f * fastSin(colorPhase * 1.7f + time * 0.3f);
            g += 0.2f * fastSin(colorPhase * 1.3f + time * 0.4f);
            b += 0.2f * fastSin(colorPhase * 2.1f + time * 0.2f);

            // Ensure bright, saturated colors
            r = 0.3f + 0.7f * std::clamp(r, 0.0f, 1.0f);
            g = 0.3f + 0.7f * std::clamp(g, 0.0f, 1.0f);
            b = 0.3f + 0.7f * std::clamp(b, 0.0f, 1.0f);

            return IM_COL32(
                static_cast<int>(r * 255),
                static_cast<int>(g * 255),
                static_cast<int>(b * 255),
                255);
        }
    }

    ImU32 PlasmaEffectBackground::createRainbowColor(float t) const
    {
        // Create rainbow colors using HSV color space
        float hue = t * 6.0f;  // 0-6 range for easier calculation
        float saturation = 0.8f;
        float value = 0.9f;

        int sector = static_cast<int>(hue);
        float fraction = hue - sector;

        float p = value * (1.0f - saturation);
        float q = value * (1.0f - saturation * fraction);
        float t_val = value * (1.0f - saturation * (1.0f - fraction));

        float r, g, b;
        switch (sector % 6)
        {
            case 0:
                r = value;
                g = t_val;
                b = p;
                break;
            case 1:
                r = q;
                g = value;
                b = p;
                break;
            case 2:
                r = p;
                g = value;
                b = t_val;
                break;
            case 3:
                r = p;
                g = q;
                b = value;
                break;
            case 4:
                r = t_val;
                g = p;
                b = value;
                break;
            case 5:
                r = value;
                g = p;
                b = q;
                break;
            default:
                r = g = b = 0.0f;
                break;
        }

        return IM_COL32(
            static_cast<int>(r * 255),
            static_cast<int>(g * 255),
            static_cast<int>(b * 255),
            255);
    }

    ImU32 PlasmaEffectBackground::createFireColor(float t) const
    {
        // Fire-like color palette
        float r = std::clamp(t * 2.0f, 0.0f, 1.0f);
        float g = std::clamp((t - 0.3f) * 2.5f, 0.0f, 1.0f);
        float b = std::clamp((t - 0.7f) * 3.0f, 0.0f, 1.0f);

        return IM_COL32(
            static_cast<int>(r * 255),
            static_cast<int>(g * 255),
            static_cast<int>(b * 255),
            255);
    }

    ImU32 PlasmaEffectBackground::createOceanColor(float t) const
    {
        // Ocean-like color palette
        float r = std::clamp(t * 0.3f, 0.0f, 1.0f);
        float g = std::clamp(0.2f + t * 0.6f, 0.0f, 1.0f);
        float b = std::clamp(0.4f + t * 0.6f, 0.0f, 1.0f);

        return IM_COL32(
            static_cast<int>(r * 255),
            static_cast<int>(g * 255),
            static_cast<int>(b * 255),
            255);
    }

    ImU32 PlasmaEffectBackground::createSpaceColor(float t) const
    {
        // Space-like color palette (purples and blues)
        float r = std::clamp(0.1f + t * 0.5f, 0.0f, 1.0f);
        float g = std::clamp(t * 0.3f, 0.0f, 1.0f);
        float b = std::clamp(0.3f + t * 0.7f, 0.0f, 1.0f);

        return IM_COL32(
            static_cast<int>(r * 255),
            static_cast<int>(g * 255),
            static_cast<int>(b * 255),
            255);
    }

    void PlasmaEffectBackground::drawPlasma(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size)
    {
        if (settings.smoothInterpolation)
        {
            drawPlasmaSmooth(drawList, origin, size);
        }
        else
        {
            drawPlasmaPixelated(drawList, origin, size);
        }
    }

    void PlasmaEffectBackground::drawPlasmaSmooth(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size)
    {
        // Draw with bilinear interpolation for smoother appearance
        float stepX = size.x / (plasmaWidth - 1);
        float stepY = size.y / (plasmaHeight - 1);

        for (int y = 0; y < plasmaHeight - 1; ++y)
        {
            for (int x = 0; x < plasmaWidth - 1; ++x)
            {
                // Get colors at four corners
                ImU32 c00 = colorBuffer[y * plasmaWidth + x];
                ImU32 c10 = colorBuffer[y * plasmaWidth + (x + 1)];
                ImU32 c01 = colorBuffer[(y + 1) * plasmaWidth + x];
                ImU32 c11 = colorBuffer[(y + 1) * plasmaWidth + (x + 1)];

                // Calculate positions
                ImVec2 p1(origin.x + x * stepX, origin.y + y * stepY);
                ImVec2 p2(origin.x + (x + 1) * stepX, origin.y + y * stepY);
                ImVec2 p3(origin.x + x * stepX, origin.y + (y + 1) * stepY);
                ImVec2 p4(origin.x + (x + 1) * stepX, origin.y + (y + 1) * stepY);

                // Draw two triangles with gradient
                drawList->AddTriangleFilled(p1, p2, p3, c00);  // Top-left triangle
                drawList->AddTriangleFilled(p2, p3, p4, c11);  // Bottom-right triangle

                // For better blending, draw additional triangles
                drawList->AddTriangleFilled(p1, p2, p4, interpolateColor(c00, c10, 0.5f));
                drawList->AddTriangleFilled(p1, p3, p4, interpolateColor(c00, c01, 0.5f));
            }
        }
    }

    void PlasmaEffectBackground::drawPlasmaPixelated(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size)
    {
        // Draw as discrete pixels for retro look
        float pixelWidth = size.x / plasmaWidth;
        float pixelHeight = size.y / plasmaHeight;

        for (int y = 0; y < plasmaHeight; ++y)
        {
            for (int x = 0; x < plasmaWidth; ++x)
            {
                ImU32 color = colorBuffer[y * plasmaWidth + x];

                ImVec2 p1(origin.x + x * pixelWidth, origin.y + y * pixelHeight);
                ImVec2 p2(p1.x + pixelWidth, p1.y + pixelHeight);

                drawList->AddRectFilled(p1, p2, color);
            }
        }
    }

    ImU32 PlasmaEffectBackground::interpolateColor(ImU32 color1, ImU32 color2, float t) const
    {
        int r1 = (color1 >> 0) & 0xFF;
        int g1 = (color1 >> 8) & 0xFF;
        int b1 = (color1 >> 16) & 0xFF;
        int a1 = (color1 >> 24) & 0xFF;

        int r2 = (color2 >> 0) & 0xFF;
        int g2 = (color2 >> 8) & 0xFF;
        int b2 = (color2 >> 16) & 0xFF;
        int a2 = (color2 >> 24) & 0xFF;

        int r = static_cast<int>(r1 * (1.0f - t) + r2 * t);
        int g = static_cast<int>(g1 * (1.0f - t) + g2 * t);
        int b = static_cast<int>(b1 * (1.0f - t) + b2 * t);
        int a = static_cast<int>(a1 * (1.0f - t) + a2 * t);

        return IM_COL32(r, g, b, a);
    }

    float PlasmaEffectBackground::normalize(float value) const
    {
        // Normalize the plasma value to [0, 1] range
        // Since we have multiple waves, the value range is roughly [-6, 6]
        // Apply additional sine for smooth wrapping
        return 0.5f + 0.5f * fastSin(value * 0.3f);
    }

    int PlasmaEffectBackground::wrapIndex(int index, int size) const
    {
        while (index < 0)
            index += size;
        while (index >= size)
            index -= size;
        return index;
    }
}
