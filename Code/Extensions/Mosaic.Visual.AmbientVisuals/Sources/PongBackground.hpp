#pragma once

#include "AmbientVisualProvider.hpp"

#include <random>

namespace Mosaic
{
    class PongBackground : public AmbientVisual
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

        // Game state for passing to shader
        struct PongState
        {
            float leftPaddleY = 0.0f;
            float rightPaddleY = 0.0f;
            float ballX = 0.0f;
            float ballY = 0.0f;
            float ballSize = 16.0f;
            float paddleWidth = 16.0f;
            float paddleHeight = 80.0f;
            float leftFlash = 0.0f;
            float rightFlash = 0.0f;
            int leftScore = 0;
            int rightScore = 0;
            float ballSpeed = 1.0f;
        } pongState;

        // Game logic (CPU-side)
        struct Ball
        {
            float x, y;
            float velocityX, velocityY;
            float baseSpeed = 400.0f;
            float currentSpeed = 400.0f;
            float maxSpeed = 800.0f;
            int hitCount = 0;
        } ball;

        struct Paddle
        {
            float y, targetY;
            float speed = 600.0f;
            float flashTime = 0.0f;
            float lastMistakeTime = 0.0f;
        } leftPaddle, rightPaddle;

        std::mt19937 rng{std::random_device{}()};
        float animationTime = 0.0f;
        double lastUpdateTime = 0.0;
        bool gameStarted = false;

        // Game dynamics
        float speedIncreasePerHit = 10.0f;
        float aiMistakeChance = 0.03f;
        float aiReactionSpeed = 0.85f;
        float paddleMargin = 60.0f;

    public:
        PongBackground() = default;
        ~PongBackground() override = default;

        bool initialize() override;
        void finalize() override;

        void update(ImVec2 const& desiredSize) override;
        void render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size) override;

    private:
        void ensureResources(ImVec2 const& desiredSize);
        void updateGameLogic(float deltaTime, ImVec2 const& size);
        void renderToTexture();

        void initializeGame(ImVec2 const& size);
        void resetBall(ImVec2 const& size);
        void updatePaddleAI(Paddle& paddle, float paddleX, ImVec2 const& size, float deltaTime);
        bool ballPaddleCollision(float ballX, float ballY, float ballSize, float paddleX, float paddleY, float paddleW, float paddleH);
    };

    class PongBackgroundProvider final : public AmbientVisualProvider
    {
        MOSAIC_DERIVED_TYPE_INFO(PongBackgroundProvider, AmbientVisualProvider)
        MOSAIC_TYPE_DISPLAY_NAME("Pong")

    public:
        PongBackgroundProvider() = default;
        ~PongBackgroundProvider() override = default;

        std::unique_ptr<AmbientVisual> createEffect() override
        {
            return std::make_unique<PongBackground>();
        }
    };
}
