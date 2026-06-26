#pragma once

#include "AmbientVisualProvider.hpp"

namespace Mosaic
{
    /// Interactive latte-art coffee cup: drag to pour milk and stir.
    class CoffeeBackground final : public AmbientVisual
    {
    public:
        CoffeeBackground() = default;
        ~CoffeeBackground() override = default;

        bool initialize() override;
        void finalize() override;
        void update(ImVec2 const& desiredSize) override;
        void render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size) override;

    private:
        void ensureResources(ImVec2 const& desiredSize);
        void destroyResources();
        void ensureFluidResources(int width, int height);
        void destroyFluidResources();

        void handleInput();
        void stepFluid(float dt);
        void renderToTexture();

        void drawFullscreen();
        void splatDye(ImVec2 const& point, float amount, float radius);
        void splatVelocity(ImVec2 const& point, ImVec2 const& value, float radius);
        void clearTexture(unsigned int texture, float r, float g, float b, float a);
        bool isInsideCup(ImVec2 const& uv) const;
        ImVec2 screenToUv(ImVec2 const& screen) const;

        // Output render target
        unsigned int glTextureId = 0;
        unsigned int glFbo = 0;
        unsigned int glVao = 0;
        unsigned int glVbo = 0;
        int rtWidth = 0;
        int rtHeight = 0;

        // Fluid simulation (half resolution)
        int simWidth = 0;
        int simHeight = 0;
        unsigned int fboSim = 0;
        unsigned int texVelocityA = 0;
        unsigned int texVelocityB = 0;
        unsigned int texDyeA = 0;
        unsigned int texDyeB = 0;
        unsigned int texPressureA = 0;
        unsigned int texPressureB = 0;
        unsigned int texDivergence = 0;
        unsigned int texCurl = 0;

        // Shader programs
        unsigned int progAdvect = 0;
        unsigned int progDivergence = 0;
        unsigned int progJacobi = 0;
        unsigned int progGradient = 0;
        unsigned int progSplatDye = 0;
        unsigned int progSplatVel = 0;
        unsigned int progCurl = 0;
        unsigned int progVorticity = 0;
        unsigned int progComposite = 0;

        // Timing / layout
        double lastUpdateTime = 0.0;
        float timeSeconds = 0.0f;
        ImVec2 renderOrigin = ImVec2(0.0f, 0.0f);
        ImVec2 renderSize = ImVec2(0.0f, 0.0f);
        ImVec2 lastMouseUv = ImVec2(-1.0f, -1.0f);
        bool hasLastMouse = false;
        bool wasPouring = false;

        // Cup geometry in UV space
        ImVec2 cupCenter = ImVec2(0.5f, 0.52f);
        float cupRadius = 0.38f;

        // Tunables (from settings)
        float swirlSpeed = 0.8f;
        float pourStrength = 0.6f;
        float stirStrength = 0.8f;
        float dyeDissipation = 0.997f;
        float velDissipation = 0.985f;
        int pressureIterations = 16;
        float vorticityStrength = 12.0f;
    };

    class CoffeeBackgroundProvider final : public AmbientVisualProvider
    {
        MOSAIC_DERIVED_TYPE_INFO(CoffeeBackgroundProvider, AmbientVisualProvider)
        MOSAIC_TYPE_DISPLAY_NAME("Coffee")

    public:
        CoffeeBackgroundProvider() = default;
        ~CoffeeBackgroundProvider() override = default;

        std::unique_ptr<AmbientVisual> createEffect() override
        {
            return std::make_unique<CoffeeBackground>();
        }
    };
}
