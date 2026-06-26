#pragma once

#include "AmbientVisualProvider.hpp"

namespace Mosaic
{
    class RetrowaveBackground : public AmbientVisual
    {
    public:
        RetrowaveBackground() = default;
        ~RetrowaveBackground() override = default;

        // AmbientVisual implementation

        bool initialize() override;
        void finalize() override;
        void update(ImVec2 const& desiredSize) override;
        void render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size) override;

    private:
        // OpenGL resources
        unsigned int glProgram = 0;
        unsigned int glVao = 0;
        unsigned int glVbo = 0;
        unsigned int glFbo = 0;
        unsigned int glTextureId = 0;
        int rtWidth = 0;
        int rtHeight = 0;

        // Animation state
        float animationTime = 0.0f;
        double lastUpdateTime = 0.0;

        // Effect parameters
        float gridSpeed = 1.0f;
        float sunPulseSpeed = 0.5f;
        float starsSpeed = 0.2f;
        float gridSpacing = 0.1f;
        int gridLinesCount = 50;

        void ensureResources(ImVec2 const& desiredSize);
        void updateAnimation();
        void renderToTexture();
    };

    /// Provider for Retrowave workspace effect
    class RetrowaveBackgroundProvider : public AmbientVisualProvider
    {
        MOSAIC_DERIVED_TYPE_INFO(RetrowaveBackgroundProvider, AmbientVisualProvider)
        MOSAIC_TYPE_DISPLAY_NAME("Retrowave")

    public:
        RetrowaveBackgroundProvider() = default;
        ~RetrowaveBackgroundProvider() override = default;

        std::unique_ptr<AmbientVisual> createEffect() override
        {
            return std::make_unique<RetrowaveBackground>();
        }
    };
}
