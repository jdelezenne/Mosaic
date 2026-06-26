#pragma once

#include "AmbientVisualProvider.hpp"

namespace Mosaic
{
    class FogBackground : public AmbientVisual
    {
    public:
        FogBackground() = default;
        ~FogBackground() override = default;

        // AmbientVisual implementation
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

        // Selected color mode: cached from SettingsService each frame
        String colorMode = "accent";
    };

    /// Provider for Fog workspace effect
    class FogBackgroundProvider : public AmbientVisualProvider
    {
        MOSAIC_DERIVED_TYPE_INFO(FogBackgroundProvider, AmbientVisualProvider)
        MOSAIC_TYPE_DISPLAY_NAME("Fog")

    public:
        FogBackgroundProvider() = default;
        ~FogBackgroundProvider() override = default;

        bool supportsForegroundMode() const override
        {
            return true;
        }

        std::unique_ptr<AmbientVisual> createEffect() override
        {
            return std::make_unique<FogBackground>();
        }
    };
}
