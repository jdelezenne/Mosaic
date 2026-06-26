#pragma once

#include "AmbientVisualProvider.hpp"

namespace Mosaic
{
    /// Animated grid background effect
    /// Creates a beautiful moving grid with accent colors and glow effects
    class GridBackground final : public AmbientVisual
    {
    public:
        GridBackground() = default;
        ~GridBackground() override = default;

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
        float timeSec = 0.0f;
        double lastUpdateTime = 0.0;
    };

    /// Provider for Grid workspace effect
    class GridBackgroundProvider : public AmbientVisualProvider
    {
        MOSAIC_DERIVED_TYPE_INFO(GridBackgroundProvider, AmbientVisualProvider)
        MOSAIC_TYPE_DISPLAY_NAME("Grid")

    public:
        GridBackgroundProvider() = default;
        ~GridBackgroundProvider() override = default;

        std::unique_ptr<AmbientVisual> createEffect() override
        {
            return std::make_unique<GridBackground>();
        }
    };
}
