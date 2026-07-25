#pragma once

#include "AmbientVisualProvider.hpp"

#include "Mosaic/Core/Foundation.hpp"

#include <random>

namespace Mosaic
{
    class FlowingBackground : public AmbientVisual
    {
    public:
        FlowingBackground() = default;
        ~FlowingBackground() override = default;

        // AmbientVisual implementation
        bool initialize() override;
        void finalize() override;
        void update(ImVec2 const& desiredSize) override;
        void render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size) override;

    private:
        struct Particle
        {
            ImVec2 position;
            ImVec2 velocity;
            float life;
            float size;
        };

        Vector<Particle> particles;
        float animationTime = 0.0f;
        double lastUpdateTime = 0.0;
    };

    /// Provider for Flowing workspace effect
    class FlowingBackgroundProvider : public AmbientVisualProvider
    {
        MOSAIC_DERIVED_TYPE_INFO(FlowingBackgroundProvider, AmbientVisualProvider)
        MOSAIC_TYPE_DISPLAY_NAME("Flowing")

    public:
        FlowingBackgroundProvider() = default;
        ~FlowingBackgroundProvider() override = default;

        bool supportsForegroundMode() const override
        {
            return true;
        }

        std::unique_ptr<AmbientVisual> createEffect() override
        {
            return std::make_unique<FlowingBackground>();
        }
    };
}
