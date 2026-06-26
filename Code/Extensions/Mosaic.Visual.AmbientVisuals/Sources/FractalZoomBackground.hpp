#pragma once

#include "AmbientVisualProvider.hpp"

namespace Mosaic
{
    /// Fractal zoom background effect
    /// Creates infinite zoom into Mandelbrot and Julia sets with color cycling
    class FractalZoomBackground final : public AmbientVisual
    {
    public:
        FractalZoomBackground() = default;
        ~FractalZoomBackground() override = default;

        // AmbientVisual implementation
        bool initialize() override;
        void finalize() override;
        void update(ImVec2 const& desiredSize) override;
        void render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size) override;

    private:
        enum class FractalType
        {
            Mandelbrot,
            Julia,
            BurningShip,
            Tricorn
        };

        struct Settings
        {
            FractalType fractalType = FractalType::Mandelbrot;
            int maxIterations = 80;  // Reduced for better colors
            float zoomSpeed = 0.15f; // Much faster zoom
            float colorCycleSpeed = 1.0f;
            float zoomDepth = 1.0f;

            // Fractal parameters
            double centerX = -0.74529; // Start at interesting location
            double centerY = 0.11307;
            double initialZoom = 2.0; // Start more zoomed in

            // Julia set specific parameters
            double juliaC_real = -0.7269;
            double juliaC_imag = 0.1889;

            // Auto-switching
            bool autoSwitchFractals = true;
            float switchInterval = 15.0f; // seconds (faster switching)

            // Visual settings
            bool smoothColoring = true;
            bool useColorPalette = true;
            int renderWidth = 200;
            int renderHeight = 150;
        };

        Settings settings;
        ImVec2 currentSize;
        float animationTime = 0.0f;
        double lastUpdateTime = 0.0;
        float lastSwitchTime = 0.0f;

        // OpenGL resources for shader-based rendering
        unsigned int glTextureId = 0;
        unsigned int glFbo = 0;
        unsigned int glProgram = 0;
        unsigned int glVao = 0;
        unsigned int glVbo = 0;

        // Cached size of render target
        int rtWidth = 0;
        int rtHeight = 0;

        // CPU-based fractal computation
        Vector<float> fractalData;
        double currentZoom = 1.0;
        double targetCenterX = -0.5;
        double targetCenterY = 0.0;

        // Interesting zoom points for different fractals
        struct ZoomPoint
        {
            double x, y;
            double zoom;
            FractalType type;
            const char* name;
        };

        static Vector<ZoomPoint> interestingPoints;
        int currentZoomPointIndex = 0;

        void ensureResources(ImVec2 const& desiredSize);
        void renderToTexture();
        void computeFractalCPU();

        // Fractal computation functions
        int mandelbrotIterations(double x0, double y0) const;
        int juliaIterations(double x0, double y0, double cReal, double cImag) const;
        int burningShipIterations(double x0, double y0) const;
        int tricornIterations(double x0, double y0) const;

        ImU32 getIterationColor(int iterations, float smoothValue, float time) const;
        ImU32 paletteColor(float t, float time) const;
        float smoothIteration(double zx, double zy, int iterations) const;

        void switchToNextZoomPoint();
        void updateZoomTarget();

        // Shader source code
        static char const* vertexShaderSource;
        static char const* fragmentShaderSource;

        // OpenGL utility functions
        unsigned int compileShader(unsigned int type, char const* source);
        unsigned int createShaderProgram();
        void destroyResources();
    };

    /// Provider for Fractal Zoom workspace effect
    class FractalZoomBackgroundProvider final : public AmbientVisualProvider
    {
        MOSAIC_DERIVED_TYPE_INFO(FractalZoomBackgroundProvider, AmbientVisualProvider)
        MOSAIC_TYPE_DISPLAY_NAME("Fractal Zoom")

    public:
        FractalZoomBackgroundProvider() = default;
        ~FractalZoomBackgroundProvider() override = default;

        std::unique_ptr<AmbientVisual> createEffect() override
        {
            return std::make_unique<FractalZoomBackground>();
        }
    };
}
