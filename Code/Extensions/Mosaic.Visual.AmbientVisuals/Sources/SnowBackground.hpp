#pragma once

#include "AmbientVisualProvider.hpp"

namespace Mosaic
{
    class SnowBackground : public AmbientVisual
    {
    public:
        SnowBackground() = default;
        ~SnowBackground() override = default;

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

    /// Provider for Snow workspace effect
    class SnowBackgroundProvider : public AmbientVisualProvider
    {
        MOSAIC_DERIVED_TYPE_INFO(SnowBackgroundProvider, AmbientVisualProvider)
        MOSAIC_TYPE_DISPLAY_NAME("Snow")

    public:
        SnowBackgroundProvider() = default;
        ~SnowBackgroundProvider() override = default;

        bool supportsForegroundMode() const override
        {
            return true;
        }

        std::unique_ptr<AmbientVisual> createEffect() override
        {
            return std::make_unique<SnowBackground>();
        }
    };
}
