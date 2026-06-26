#pragma once

#include "AmbientVisualProvider.hpp"

namespace Mosaic
{
    /// Gentle breathing/pulsing gradient background effect
    /// Creates soft, organic color transitions that pulse gently like breathing
    class BreathingBackground final : public AmbientVisual
    {
    public:
        BreathingBackground() = default;
        ~BreathingBackground() override = default;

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

    /// Provider for Breathing workspace effect
    class BreathingBackgroundProvider : public AmbientVisualProvider
    {
        MOSAIC_DERIVED_TYPE_INFO(BreathingBackgroundProvider, AmbientVisualProvider)
        MOSAIC_TYPE_DISPLAY_NAME("Breathing")

    public:
        BreathingBackgroundProvider() = default;
        ~BreathingBackgroundProvider() override = default;

        std::unique_ptr<AmbientVisual> createEffect() override
        {
            return std::make_unique<BreathingBackground>();
        }
    };
}
