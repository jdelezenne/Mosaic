#pragma once

#include "AmbientVisualProvider.hpp"

#include <array>

namespace Mosaic
{
    struct CachedImage;
    /// @brief 3D Maze background effect inspired by Windows 95 3D Maze screensaver
    /// Creates an animated first-person view of navigating through a textured 3D maze
    class MazeBackground final : public AmbientVisual
    {
    public:
        MazeBackground() = default;
        ~MazeBackground() override = default;

        // AmbientVisual implementation
        bool initialize() override;
        void finalize() override;
        void update(ImVec2 const& desiredSize) override;
        void render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size) override;

    private:
        void ensureResources(ImVec2 const& desiredSize);
        void renderToTexture();
        void loadTextures();
        void generateMaze();
        void updateCamera();

        // Maze structure
        struct MazeCell
        {
            bool topWall = true;
            bool rightWall = true;
            bool bottomWall = true;
            bool leftWall = true;
        };

        // GL resources
        unsigned int glTextureId = 0;
        unsigned int glFbo = 0;
        unsigned int glProgram = 0;
        unsigned int glVao = 0;
        unsigned int glVbo = 0;

        // Texture resources (managed by ImageCache)
        CachedImage const* floorTexture = nullptr;
        CachedImage const* ceilingTexture = nullptr;
        CachedImage const* wallTexture = nullptr;

        // Geometry caches
        Vector<float> wallVertices;
        Vector<float> floorVertices;
        Vector<float> ceilingVertices;

        // Cached size of render target
        int rtWidth = 0;
        int rtHeight = 0;

        // Maze data
        static constexpr int MazeWidth = 21;
        static constexpr int MazeHeight = 21;
        std::array<std::array<MazeCell, MazeHeight>, MazeWidth> maze;

        // Camera state
        float cameraX = 0.0f;     // Center of tunnel
        float cameraZ = -40.0f;   // Start at back of tunnel
        float cameraY = 0.5f;     // Eye level
        float cameraAngle = 0.0f; // Face down the tunnel
        float cameraSpeed = 1.0f;
        float turnSpeed = 45.0f; // degrees per second

        // Animation state
        double lastUpdateTime = 0.0;
        float nextDirectionChangeTime = 0.0f;
        int currentDirection = 0; // 0=forward, 1=turn left, 2=turn right, 3=backward

        // Movement state
        float targetAngle = 0.0f;
        bool isMovingForward = true;
        float distanceToNextCell = 0.0f;

        // Maze generation
        void generateMazeRecursive(int x, int y, Vector<Vector<bool>>& visited);
        // Geometry generation
        Vector<float> generateMazeGeometry();
        void addWallQuad(Vector<float>& vertices, float x, float z, float size, float height);
        void addFloorQuad(Vector<float>& vertices, float x, float z, float size);
        void addCeilingQuad(Vector<float>& vertices, float x, float z, float size, float height);
        void addQuad(Vector<float>& vertices,
                     float x1,
                     float y1,
                     float z1,
                     float x2,
                     float y2,
                     float z2,
                     float x3,
                     float y3,
                     float z3,
                     float x4,
                     float y4,
                     float z4,
                     float nx,
                     float ny,
                     float nz);
        void renderMazeGeometry();
    };

    /// Provider for Maze workspace effect
    class MazeBackgroundProvider : public AmbientVisualProvider
    {
        MOSAIC_DERIVED_TYPE_INFO(MazeBackgroundProvider, AmbientVisualProvider)
        MOSAIC_TYPE_DISPLAY_NAME("3D Maze")

    public:
        MazeBackgroundProvider() = default;
        ~MazeBackgroundProvider() override = default;

        std::unique_ptr<AmbientVisual> createEffect() override
        {
            return std::make_unique<MazeBackground>();
        }
    };
}
