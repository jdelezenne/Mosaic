#pragma once

#include "AmbientVisualProvider.hpp"

namespace Mosaic
{
    /// Shader-based animated dots background effect
    /// Creates beautiful layered dot patterns with glow effects and anti-aliasing
    class DotsBackground final : public AmbientVisual
    {
    public:
        DotsBackground() = default;
        ~DotsBackground() override = default;

        // AmbientVisual implementation
        bool initialize() override;
        void finalize() override;
        void update(ImVec2 const& desiredSize) override;
        void render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size) override;

    private:
        void ensureResources(ImVec2 const& desiredSize);
        void renderToTexture();

        // GL resources
        unsigned int glTextureId = 0;
        unsigned int glFbo = 0;
        unsigned int glProgram = 0;
        unsigned int glVao = 0;
        unsigned int glVbo = 0;

        // Cached size of render target
        int rtWidth = 0;
        int rtHeight = 0;

        // Animation state
        float animationTime = 0.0f;
        double lastUpdateTime = 0.0;
    };

    /// Provider for Dots workspace effect
    class DotsBackgroundProvider : public AmbientVisualProvider
    {
        MOSAIC_DERIVED_TYPE_INFO(DotsBackgroundProvider, AmbientVisualProvider)
        MOSAIC_TYPE_DISPLAY_NAME("Dots")

    public:
        DotsBackgroundProvider() = default;
        ~DotsBackgroundProvider() override = default;

        bool supportsForegroundMode() const override
        {
            return true;
        }

        std::unique_ptr<AmbientVisual> createEffect() override
        {
            return std::make_unique<DotsBackground>();
        }
    };
}
