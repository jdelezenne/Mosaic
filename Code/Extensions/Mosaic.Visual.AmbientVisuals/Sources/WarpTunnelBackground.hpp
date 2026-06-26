#pragma once

#include "AmbientVisualProvider.hpp"

namespace Mosaic
{
    class WarpTunnelBackground : public AmbientVisual
    {
    public:
        enum class Direction
        {
            Forward,
            Backward
        };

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

    public:
        WarpTunnelBackground() = default;
        ~WarpTunnelBackground() override = default;

        bool initialize() override;
        void finalize() override;
        void update(ImVec2 const& desiredSize) override;
        void render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size) override;

    private:
        void ensureResources(ImVec2 const& desiredSize);
        void renderToTexture();
    };

    class WarpTunnelBackgroundProvider final : public AmbientVisualProvider
    {
        MOSAIC_DERIVED_TYPE_INFO(WarpTunnelBackgroundProvider, AmbientVisualProvider)
        MOSAIC_TYPE_DISPLAY_NAME("Warp Tunnel")

    public:
        WarpTunnelBackgroundProvider() = default;
        ~WarpTunnelBackgroundProvider() override = default;

        std::unique_ptr<AmbientVisual> createEffect() override
        {
            return std::make_unique<WarpTunnelBackground>();
        }
    };
}
