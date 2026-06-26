#pragma once

#include "AmbientVisualProvider.hpp"

namespace Mosaic
{
    /// Shader-based metaballs background effect
    /// Creates fluid organic shapes that merge and blend together
    class MetaballsBackground final : public AmbientVisual
    {
    public:
        MetaballsBackground() = default;
        ~MetaballsBackground() override = default;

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

    /// Provider for Metaballs workspace effect
    class MetaballsBackgroundProvider : public AmbientVisualProvider
    {
        MOSAIC_DERIVED_TYPE_INFO(MetaballsBackgroundProvider, AmbientVisualProvider)
        MOSAIC_TYPE_DISPLAY_NAME("Metaballs")

    public:
        MetaballsBackgroundProvider() = default;
        ~MetaballsBackgroundProvider() override = default;

        std::unique_ptr<AmbientVisual> createEffect() override
        {
            return std::make_unique<MetaballsBackground>();
        }
    };
}
