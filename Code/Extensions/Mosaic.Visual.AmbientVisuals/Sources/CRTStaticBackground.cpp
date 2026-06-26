#include "CRTStaticBackground.hpp"

#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/MathUtilities.hpp"

#include <algorithm>

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(CRTStaticBackgroundProvider)
    bool CRTStaticBackground::initialize()
    {
        MOSAIC_LOG_DEBUG("CRTStaticBackground", "Initializing CRT static effect");

        // Initialize random number generator
        std::random_device rd;
        rng.seed(rd());

        return true;
    }

    void CRTStaticBackground::finalize()
    {
        MOSAIC_LOG_DEBUG("CRTStaticBackground", "Finalizing CRT static effect");
        staticNoise.removeAll();
        snowParticles.removeAll();
    }

    void CRTStaticBackground::update(ImVec2 const& desiredSize)
    {
        double currentTime = ImGui::GetTime();
        float deltaTime = static_cast<float>(currentTime - lastUpdateTime);
        lastUpdateTime = currentTime;

        animationTime += deltaTime;

        // Resize static buffer if needed
        if (currentSize.x != desiredSize.x || currentSize.y != desiredSize.y)
        {
            currentSize = desiredSize;
            resizeStaticBuffer(desiredSize);
            initializeSnowParticles(desiredSize);
        }

        // Update various effects
        updateStaticNoise();
        updateScanlines(deltaTime);
        updateBadSignal(deltaTime);
        updateSnow(deltaTime);
    }

    void CRTStaticBackground::render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size)
    {
        if (staticNoise.isEmpty())
        {
            return;
        }

        // Draw base static
        drawStatic(drawList, origin, size);

        // Draw scanlines
        if (settings.showScanlines)
        {
            drawScanlines(drawList, origin, size);
        }

        // Draw interference patterns
        if (settings.showInterference)
        {
            drawInterference(drawList, origin, size);
        }

        // Draw rolling distortion
        if (settings.showRolling)
        {
            drawRolling(drawList, origin, size);
        }

        // Draw snow effect
        if (settings.showSnow)
        {
            drawSnow(drawList, origin, size);
        }
    }

    void CRTStaticBackground::updateStaticNoise()
    {
        float currentTime = static_cast<float>(ImGui::GetTime());

        if (currentTime - lastStaticUpdate >= 1.0f / settings.staticSpeed)
        {
            generateStaticNoise();
            lastStaticUpdate = currentTime;
        }
    }

    void CRTStaticBackground::updateScanlines(float deltaTime)
    {
        scanlineOffset += settings.scanlineSpeed * deltaTime;

        // Wrap around
        if (scanlineOffset >= settings.scanlineSpacing)
        {
            scanlineOffset -= settings.scanlineSpacing;
        }
    }

    void CRTStaticBackground::updateBadSignal(float deltaTime)
    {
        if (inBadSignalMode)
        {
            badSignalTimer -= deltaTime;
            if (badSignalTimer <= 0.0f)
            {
                inBadSignalMode = false;
            }
        }
        else if (settings.showBadSignal)
        {
            if (floatDist(rng) < settings.badSignalProbability)
            {
                inBadSignalMode = true;
                badSignalTimer = settings.badSignalDuration;
            }
        }
    }

    void CRTStaticBackground::updateSnow(float deltaTime)
    {
        for (auto& particle : snowParticles)
        {
            particle.position.y += particle.velocity * deltaTime;

            // Reset particle if it goes off screen
            if (particle.position.y > currentSize.y + particle.size)
            {
                particle.position.y = -particle.size;
                particle.position.x = floatDist(rng) * currentSize.x;
                particle.velocity = settings.snowSpeed * (0.5f + floatDist(rng) * 0.5f);
                particle.alpha = 0.3f + floatDist(rng) * 0.4f;
            }
        }
    }

    void CRTStaticBackground::generateStaticNoise()
    {
        for (int i = 0; i < staticWidth * staticHeight; ++i)
        {
            // Generate noise with some correlation to previous frame for less jarring transitions
            float newNoise = floatDist(rng);
            float oldNoise = staticNoise[i];
            staticNoise[i] = oldNoise * 0.1f + newNoise * 0.9f;

            // Apply intensity scaling
            staticNoise[i] *= settings.staticIntensity;
        }
    }

    void CRTStaticBackground::drawStatic(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size)
    {
        if (staticWidth == 0 || staticHeight == 0)
        {
            return;
        }

        float pixelWidth = size.x / staticWidth;
        float pixelHeight = size.y / staticHeight;

        // Calculate brightness modulation
        float globalBrightness = 1.0f + (floatDist(rng) - 0.5f) * settings.brightnessFlicker;

        // Bad signal mode effects
        if (inBadSignalMode)
        {
            globalBrightness *= 0.3f + floatDist(rng) * 0.4f;
        }

        for (int y = 0; y < staticHeight; ++y)
        {
            for (int x = 0; x < staticWidth; ++x)
            {
                float noise = staticNoise[y * staticWidth + x];

                // Convert noise to grayscale intensity
                float intensity = noise * globalBrightness;
                intensity = std::clamp(intensity, 0.0f, 1.0f);

                // Apply contrast boost
                intensity = std::pow(intensity, 1.0f / settings.contrastBoost);

                // Convert to color
                int grayValue = static_cast<int>(intensity * 255);
                ImU32 baseColor = IM_COL32(grayValue, grayValue, grayValue, 255);

                // Apply color tint
                baseColor = modulateColor(baseColor, 1.0f, 1.0f);

                // Tint with static color
                int r = (baseColor >> 0) & 0xFF;
                int g = (baseColor >> 8) & 0xFF;
                int b = (baseColor >> 16) & 0xFF;
                int a = (baseColor >> 24) & 0xFF;

                int tintR = (settings.staticColorTint >> 0) & 0xFF;
                int tintG = (settings.staticColorTint >> 8) & 0xFF;
                int tintB = (settings.staticColorTint >> 16) & 0xFF;

                r = (r * tintR) / 255;
                g = (g * tintG) / 255;
                b = (b * tintB) / 255;

                ImU32 finalColor = IM_COL32(r, g, b, a);

                // Draw pixel
                if (intensity > 0.1f)  // Skip very dark pixels for performance
                {
                    ImVec2 pos1(origin.x + x * pixelWidth, origin.y + y * pixelHeight);
                    ImVec2 pos2(pos1.x + pixelWidth, pos1.y + pixelHeight);
                    drawList->AddRectFilled(pos1, pos2, finalColor);
                }
            }
        }
    }

    void CRTStaticBackground::drawScanlines(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size)
    {
        float currentOffset = scanlineOffset;
        ImU32 scanlineColor = IM_COL32(0, 0, 0, static_cast<int>(settings.scanlineAlpha * 255));

        // Draw horizontal scanlines
        for (float y = currentOffset; y < size.y; y += settings.scanlineSpacing)
        {
            ImVec2 p1(origin.x, origin.y + y);
            ImVec2 p2(origin.x + size.x, origin.y + y + settings.scanlineThickness);
            drawList->AddRectFilled(p1, p2, scanlineColor);
        }

        // Draw some vertical scanlines for CRT effect
        float verticalSpacing = settings.scanlineSpacing * 2.0f;
        for (float x = 0; x < size.x; x += verticalSpacing)
        {
            ImU32 vertScanlineColor = IM_COL32(0, 0, 0, static_cast<int>(settings.scanlineAlpha * 128));
            ImVec2 p1(origin.x + x, origin.y);
            ImVec2 p2(origin.x + x + 1.0f, origin.y + size.y);
            drawList->AddLine(p1, p2, vertScanlineColor);
        }
    }

    void CRTStaticBackground::drawInterference(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size)
    {
        int numLines = static_cast<int>(size.y / 4.0f);

        for (int i = 0; i < numLines; ++i)
        {
            float y = (static_cast<float>(i) / numLines) * size.y;
            float interferenceValue = getInterferenceValue(0, y, animationTime);

            if (std::abs(interferenceValue) > 0.3f)
            {
                int alpha = static_cast<int>(settings.interferenceAlpha * std::abs(interferenceValue) * 255);
                alpha = std::clamp(alpha, 0, 255);

                ImU32 color = interferenceValue > 0 ? IM_COL32(255, 255, 255, alpha) : IM_COL32(0, 0, 0, alpha);

                ImVec2 p1(origin.x, origin.y + y);
                ImVec2 p2(origin.x + size.x, origin.y + y + 2.0f);
                drawList->AddRectFilled(p1, p2, color);
            }
        }
    }

    void CRTStaticBackground::drawRolling(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size)
    {
        // Draw rolling bands that distort the image
        int numBands = 8;
        for (int band = 0; band < numBands; ++band)
        {
            float bandY = (static_cast<float>(band) / numBands) * size.y;
            float bandHeight = size.y / numBands;

            float offset = getRollingOffset(bandY, animationTime);

            if (std::abs(offset) > 0.5f)
            {
                // Draw distortion effect as semi-transparent overlay
                int alpha = static_cast<int>(std::abs(offset) * 60);
                alpha = std::clamp(alpha, 0, 120);

                ImU32 color = IM_COL32(100, 100, 120, alpha);

                ImVec2 p1(origin.x, origin.y + bandY);
                ImVec2 p2(origin.x + size.x, origin.y + bandY + bandHeight);
                drawList->AddRectFilled(p1, p2, color);

                // Add some horizontal lines to simulate signal distortion
                for (float lineY = bandY; lineY < bandY + bandHeight; lineY += 3.0f)
                {
                    float lineOffset = offset * settings.rollingIntensity;
                    ImVec2 lineStart(origin.x + lineOffset, origin.y + lineY);
                    ImVec2 lineEnd(origin.x + size.x + lineOffset, origin.y + lineY);

                    ImU32 lineColor = IM_COL32(150, 150, 180, alpha);
                    drawList->AddLine(lineStart, lineEnd, lineColor);
                }
            }
        }
    }

    void CRTStaticBackground::drawSnow(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size)
    {
        for (auto const& particle : snowParticles)
        {
            if (particle.position.y >= -particle.size && particle.position.y <= size.y + particle.size)
            {
                int alpha = static_cast<int>(particle.alpha * 255);
                ImU32 color = IM_COL32(255, 255, 255, alpha);

                ImVec2 center(origin.x + particle.position.x, origin.y + particle.position.y);
                float radius = particle.size * 0.5f;

                drawList->AddCircleFilled(center, radius, color, 6);
            }
        }
    }

    float CRTStaticBackground::getInterferenceValue([[maybe_unused]] float x, float y, float time) const
    {
        // Create interference patterns using sine waves
        float wave1 = std::sin((y / currentSize.y) * settings.interferenceFrequency * Mosaic::MathUtilities::Tau + time * settings.interferenceSpeed);
        float wave2 = std::sin((y / currentSize.y) * settings.interferenceFrequency * 1.3f * Mosaic::MathUtilities::Tau + time * settings.interferenceSpeed * 1.7f);
        float wave3 = std::sin((y / currentSize.y) * settings.interferenceFrequency * 0.7f * Mosaic::MathUtilities::Tau + time * settings.interferenceSpeed * 0.8f);

        return (wave1 + wave2 * 0.5f + wave3 * 0.3f) / 1.8f;
    }

    float CRTStaticBackground::getRollingOffset(float y, float time) const
    {
        // Create rolling effect using multiple frequency components
        float normalizedY = y / currentSize.y;
        float roll1 = std::sin(normalizedY * Mosaic::MathUtilities::Tau + time * settings.rollingSpeed * Mosaic::MathUtilities::Tau);
        float roll2 = std::sin(normalizedY * 2.0f * Mosaic::MathUtilities::Tau + time * settings.rollingSpeed * 1.3f * Mosaic::MathUtilities::Tau);

        return (roll1 + roll2 * 0.3f) * settings.rollingIntensity;
    }

    ImU32 CRTStaticBackground::modulateColor(ImU32 baseColor, float brightness, float contrast) const
    {
        int r = (baseColor >> 0) & 0xFF;
        int g = (baseColor >> 8) & 0xFF;
        int b = (baseColor >> 16) & 0xFF;
        int a = (baseColor >> 24) & 0xFF;

        // Apply brightness
        r = static_cast<int>(r * brightness);
        g = static_cast<int>(g * brightness);
        b = static_cast<int>(b * brightness);

        // Apply contrast
        r = static_cast<int>((r - 128) * contrast + 128);
        g = static_cast<int>((g - 128) * contrast + 128);
        b = static_cast<int>((b - 128) * contrast + 128);

        // Clamp values
        r = std::clamp(r, 0, 255);
        g = std::clamp(g, 0, 255);
        b = std::clamp(b, 0, 255);

        return IM_COL32(r, g, b, a);
    }

    void CRTStaticBackground::resizeStaticBuffer(ImVec2 const& size)
    {
        staticWidth = std::max(1, static_cast<int>(size.x / settings.pixelSize));
        staticHeight = std::max(1, static_cast<int>(size.y / settings.pixelSize));

        // Limit maximum size for performance
        staticWidth = std::min(staticWidth, 300);
        staticHeight = std::min(staticHeight, 200);

        staticNoise.resize(staticWidth * staticHeight);
        generateStaticNoise();

        MOSAIC_LOG_DEBUG("CRTStaticBackground", "Static buffer resized to {}x{}", staticWidth, staticHeight);
    }

    void CRTStaticBackground::initializeSnowParticles(ImVec2 const& size)
    {
        int numParticles = static_cast<int>(size.x * size.y * settings.snowDensity / 10000.0f);
        numParticles = std::clamp(numParticles, 10, 200);  // Reasonable limits

        snowParticles.removeAll();
        snowParticles.reserve(numParticles);

        for (int i = 0; i < numParticles; ++i)
        {
            SnowParticle particle;
            particle.position.x = floatDist(rng) * size.x;
            particle.position.y = floatDist(rng) * size.y;
            particle.velocity = settings.snowSpeed * (0.5f + floatDist(rng) * 0.5f);
            particle.size = 1.0f + floatDist(rng) * 2.0f;
            particle.alpha = 0.3f + floatDist(rng) * 0.4f;
            snowParticles.append(particle);
        }

        MOSAIC_LOG_DEBUG("CRTStaticBackground", "Initialized {} snow particles", numParticles);
    }
}
