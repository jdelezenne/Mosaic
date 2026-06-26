#pragma once

#include "AmbientVisualProvider.hpp"
#include <array>

namespace Mosaic
{
    class TetrisBackground : public AmbientVisual
    {
    public:
        TetrisBackground() = default;
        ~TetrisBackground() override = default;

        bool initialize() override;
        void finalize() override;
        void update(ImVec2 const& desiredSize) override;
        void render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size) override;

    private:
        struct ActivePiece
        {
            int shapeIndex = 0;
            int rotation = 0;
            int x = 0;
            int y = 0;
        };

        // OpenGL resources
        unsigned int glTextureId = 0;
        unsigned int glFbo = 0;
        unsigned int glProgram = 0;
        unsigned int glVao = 0;
        unsigned int glVbo = 0;
        unsigned int glBoardTex = 0;
        bool shaderCompileTried = false;

        int rtWidth = 0;
        int rtHeight = 0;

        // Game state
        static constexpr int BoardColumns = 10;
        static constexpr int BoardRows = 20;
        std::array<std::array<int, BoardColumns>, BoardRows> board{};
        ActivePiece piece;
        float dropInterval = 0.35f;
        float horizontalStepInterval = 0.04f;
        float dropAccumulator = 0.0f;
        float horizontalAccumulator = 0.0f;
        double lastUpdateTime = 0.0;
        bool initialized = false;
        bool gameOver = false;
        float gameOverTimer = 0.0f;

        // Rendering params
        float blockPadding = 1.5f;

        // Helpers
        void ensureResources(ImVec2 const& desiredSize);
        void renderToTexture();

        void resetBoard();
        void spawnPiece();
        bool canMove(int dx, int dy, int nextRotation) const;
        void lockPiece();
        void clearFullLines();
        void rotatePiece();
        void computePlacementPlan();
        int evaluatePlacement(int testRotation, int testX) const;
        int computeDropYFor(int testRotation, int testX) const;
        bool canFitAt(int testRotation, int testX, int testY) const;

        // Piece definitions: 7 tetrominoes x 4 rotations x 4 blocks (x,y)
        static int const* getShape(int shapeIndex, int rotation);

        int targetX = 0;
        int targetRotation = 0;
        bool hasPlan = false;
    };

    class TetrisBackgroundProvider : public AmbientVisualProvider
    {
        MOSAIC_DERIVED_TYPE_INFO(TetrisBackgroundProvider, AmbientVisualProvider)
        MOSAIC_TYPE_DISPLAY_NAME("Tetris")

    public:
        TetrisBackgroundProvider() = default;
        ~TetrisBackgroundProvider() override = default;

        bool supportsForegroundMode() const override
        {
            return true;
        }

        std::unique_ptr<AmbientVisual> createEffect() override
        {
            return std::make_unique<TetrisBackground>();
        }
    };
}
