#pragma once

#include "AmbientVisualProvider.hpp"
#include "AmbientVisualService.hpp"
#include "Mosaic/Core/Common.hpp"
#include "Mosaic/Extensions/Extension.hpp"

#include "Mosaic/Core/Foundation.hpp"

#include <random>

namespace Mosaic
{
    class StarsBackground : public AmbientVisual
    {
    private:
        struct Star
        {
            float x, y;
            float brightness;
            float twinklePhase;
            float twinkleSpeed;
            float size;
        };

        Vector<Star> stars;
        std::mt19937 rng{std::random_device{}()};
        float animationTime = 0.0f;
        double lastUpdateTime = 0.0;
        ImVec2 lastSize{0, 0};

    public:
        StarsBackground() = default;
        ~StarsBackground() override = default;

        bool initialize() override;
        void finalize() override;

        void update(ImVec2 const& desiredSize) override;
        void render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size) override;

    private:
        void generateStars(ImVec2 const& size);
    };

    class StarsBackgroundProvider final : public AmbientVisualProvider
    {
        MOSAIC_DERIVED_TYPE_INFO(StarsBackgroundProvider, AmbientVisualProvider)
        MOSAIC_TYPE_DISPLAY_NAME("Stars")

    public:
        StarsBackgroundProvider() = default;
        ~StarsBackgroundProvider() override = default;

        bool supportsForegroundMode() const override
        {
            return true;
        }

        std::unique_ptr<AmbientVisual> createEffect() override
        {
            return std::make_unique<StarsBackground>();
        }
    };
}
