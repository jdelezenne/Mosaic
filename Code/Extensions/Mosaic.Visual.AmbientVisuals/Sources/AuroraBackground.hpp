#pragma once

#include "AmbientVisualProvider.hpp"
#include "AmbientVisualService.hpp"

#include "Mosaic/Core/Common.hpp"
#include "Mosaic/Extensions/Extension.hpp"

namespace Mosaic
{
    class AuroraBackground : public AmbientVisual
    {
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
        AuroraBackground() = default;
        ~AuroraBackground() override = default;

        void finalize() override;
        void render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size) override;

    private:
        void ensureResources(ImVec2 const& desiredSize);
        void renderToTexture();
    };

    class AuroraBackgroundProvider final : public AmbientVisualProvider
    {
        MOSAIC_DERIVED_TYPE_INFO(AuroraBackgroundProvider, AmbientVisualProvider)
        MOSAIC_TYPE_DISPLAY_NAME("Aurora")

    public:
        AuroraBackgroundProvider() = default;
        ~AuroraBackgroundProvider() override = default;

        // AmbientVisualProvider interface
        std::unique_ptr<AmbientVisual> createEffect() override
        {
            return std::make_unique<AuroraBackground>();
        }
    };
}
