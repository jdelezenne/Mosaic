#pragma once

#include "AmbientVisualProvider.hpp"

namespace Mosaic
{
    struct CachedImage;

    class BoingBallBackground final : public AmbientVisual
    {
    public:
        BoingBallBackground() = default;
        ~BoingBallBackground() override = default;

        bool initialize() override;
        void finalize() override;
        void update(ImVec2 const& desiredSize) override;
        void render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size) override;

    private:
        void ensureResources(ImVec2 const& desiredSize);
        void renderToTexture();
        void generateSphere();
        void updateBallPhysics(float deltaTime);
        void renderGrid();
        void renderBall();
        void renderShadow();

        // OpenGL resources
        GLuint glTextureId = 0;
        GLuint glFbo = 0;
        GLuint glDepthBuffer = 0;
        GLuint glProgram = 0;
        GLuint glVao = 0;
        GLuint glVbo = 0;
        GLuint glEbo = 0;

        // Grid rendering resources
        GLuint gridVao = 0;
        GLuint gridVbo = 0;
        GLuint gridProgram = 0;

        // Shadow rendering resources
        GLuint shadowVao = 0;
        GLuint shadowVbo = 0;
        GLuint shadowProgram = 0;

        // Cached size of render target
        int rtWidth = 0;
        int rtHeight = 0;

        // Sphere geometry
        Vector<float> sphereVertices;
        Vector<uint32> sphereIndices;
        size_t sphereIndexCount = 0;

        // Grid geometry
        Vector<float> gridVertices;
        size_t gridVertexCount = 0;

        // Animation and physics state
        float animationTime = 0.0f;
        double lastUpdateTime = 0.0;

        // Ball physics
        float ballX = 0.0f;
        float ballY = 6.0f; // Start higher for dramatic bounce
        float ballZ = 2.0f; // Start closer to camera
        float velocityX = 2.5f;
        float velocityY = 0.0f;
        float velocityZ = 0.8f; // Much slower Z movement to stay closer
        float ballRotationX = 0.0f;
        float ballRotationY = 0.0f;
        float ballRotationZ = 0.0f;
        float rotationSpeedX = 45.0f;
        float rotationSpeedY = 60.0f;
        float rotationSpeedZ = 30.0f;

        // Physics constants
        static constexpr float Gravity = -7.0f;           // Lighter gravity for higher bounces
        static constexpr float BounceRestitution = 0.92f; // Higher restitution for bouncier ball
        static constexpr float FloorY = 0.5f;
        static constexpr float BallRadius = 0.5f;
        static constexpr float BoundaryX = 4.0f; // Smaller boundaries to keep in view
        static constexpr float BoundaryZ = 1.5f; // Much smaller Z range to stay close

        // Sphere generation parameters
        static constexpr int SphereStacks = 20;
        static constexpr int SphereSlices = 40;

        // Grid parameters
        static constexpr int GridSize = 20;
        static constexpr float GridSpacing = 1.0f;
    };

    class BoingBallBackgroundProvider : public AmbientVisualProvider
    {
        MOSAIC_DERIVED_TYPE_INFO(BoingBallBackgroundProvider, AmbientVisualProvider)
        MOSAIC_TYPE_DISPLAY_NAME("Amiga Boing Ball")

    public:
        BoingBallBackgroundProvider() = default;
        ~BoingBallBackgroundProvider() override = default;

        bool supportsForegroundMode() const override
        {
            return true;
        }

        std::unique_ptr<AmbientVisual> createEffect() override
        {
            return std::make_unique<BoingBallBackground>();
        }
    };
}
