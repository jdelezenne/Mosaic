#include "PongBackground.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Graphics/GraphicsUtilities.hpp"

#include <algorithm>
#include <cmath>

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(PongBackgroundProvider)
    namespace
    {
        constexpr char const* VertexShader = R"(
            #version 330 core
            layout(location = 0) in vec2 aPos;
            out vec2 vUV;
            
            void main()
            {
                vUV = aPos * 0.5 + 0.5; // Convert from [-1,1] to [0,1]
                gl_Position = vec4(aPos, 0.0, 1.0);
            }
        )";

        constexpr char const* FragmentShader = R"(
            #version 330 core
            in vec2 vUV;
            out vec4 FragColor;
            
            uniform vec2 uResolution;
            uniform float uTime;
            
            // Pong game state
            uniform float uLeftPaddleY;
            uniform float uRightPaddleY;
            uniform float uBallX;
            uniform float uBallY;
            uniform float uBallSize;
            uniform float uPaddleWidth;
            uniform float uPaddleHeight;
            uniform float uLeftFlash;
            uniform float uRightFlash;
            uniform float uBallSpeed;
            uniform int uLeftScore;
            uniform int uRightScore;
            uniform float uPaddleMargin;
            
            // Simple box function for pixelated look
            float box(vec2 p, vec2 b)
            {
                vec2 d = abs(p) - b;
                return step(max(d.x, d.y), 0.0);
            }
            
            void main()
            {
                // Use UV coordinates directly (AddImage handles Y-flip)
                vec2 uv = vUV;
                vec2 pixel = uv * uResolution;
                
                // Black background
                vec3 color = vec3(0.0);
                
                // Left paddle
                vec2 leftPaddlePos = vec2(uPaddleMargin + uPaddleWidth * 0.5, uLeftPaddleY + uPaddleHeight * 0.5);
                vec2 leftPaddleSize = vec2(uPaddleWidth * 0.5, uPaddleHeight * 0.5);
                float leftPaddle = box(pixel - leftPaddlePos, leftPaddleSize);
                
                // Left paddle glow
                if (uLeftFlash > 0.0)
                {
                    vec2 glowSize = leftPaddleSize + vec2(8.0 * uLeftFlash);
                    float glow = box(pixel - leftPaddlePos, glowSize);
                    leftPaddle = max(leftPaddle, glow * uLeftFlash * 0.5);
                }
                
                // Right paddle
                vec2 rightPaddlePos = vec2(uResolution.x - uPaddleMargin - uPaddleWidth * 0.5, uRightPaddleY + uPaddleHeight * 0.5);
                vec2 rightPaddleSize = vec2(uPaddleWidth * 0.5, uPaddleHeight * 0.5);
                float rightPaddle = box(pixel - rightPaddlePos, rightPaddleSize);
                
                // Right paddle glow
                if (uRightFlash > 0.0)
                {
                    vec2 glowSize = rightPaddleSize + vec2(8.0 * uRightFlash);
                    float glow = box(pixel - rightPaddlePos, glowSize);
                    rightPaddle = max(rightPaddle, glow * uRightFlash * 0.5);
                }
                
                // Ball
                vec2 ballPos = vec2(uBallX + uBallSize * 0.5, uBallY + uBallSize * 0.5);
                vec2 ballSize = vec2(uBallSize * 0.5);
                float ball = box(pixel - ballPos, ballSize);
                
                // Ball trail for high speed
                if (uBallSpeed > 1.5)
                {
                    float trailLength = (uBallSpeed - 1.0) * 15.0;
                    vec2 trailDir = vec2(sign(uBallX - uResolution.x * 0.5), 0.0);
                    
                    for (int i = 1; i <= 3; i++)
                    {
                        vec2 trailPos = ballPos - trailDir * float(i) * trailLength / 3.0;
                        float trailAlpha = 1.0 - float(i) / 3.0;
                        float trail = box(pixel - trailPos, ballSize * 0.8) * trailAlpha * 0.4;
                        ball = max(ball, trail);
                    }
                }
                
                // Center line (dashed)
                float centerX = uResolution.x * 0.5;
                float dashHeight = 20.0;
                float dashGap = 20.0;
                float dashWidth = 4.0;
                
                float centerLine = 0.0;
                if (abs(pixel.x - centerX) < dashWidth * 0.5)
                {
                    float y = pixel.y;
                    float dashCycle = dashHeight + dashGap;
                    float dashPhase = mod(y, dashCycle);
                    centerLine = step(dashPhase, dashHeight);
                }
                
                // Score display
                float score = 0.0;
                
                // Left score
                vec2 leftScoreStart = vec2(uResolution.x * 0.25 - 50.0, 40.0);
                for (int i = 0; i < 10 && i < uLeftScore; i++)
                {
                    vec2 blockPos = leftScoreStart + vec2(float(i % 5) * 20.0, float(i / 5) * 20.0);
                    float block = box(pixel - blockPos - vec2(8.0), vec2(8.0));
                    score = max(score, block);
                }
                
                // Right score
                vec2 rightScoreStart = vec2(uResolution.x * 0.75 - 50.0, 40.0);
                for (int i = 0; i < 10 && i < uRightScore; i++)
                {
                    vec2 blockPos = rightScoreStart + vec2(float(i % 5) * 20.0, float(i / 5) * 20.0);
                    float block = box(pixel - blockPos - vec2(8.0), vec2(8.0));
                    score = max(score, block);
                }
                
                // Combine all elements
                float gameElement = max(leftPaddle, max(rightPaddle, max(ball, max(centerLine, score))));
                
                // White game elements on black background
                color = mix(vec3(0.0), vec3(1.0), gameElement);
                
                FragColor = vec4(color, 1.0);
            }
        )";
    }

    bool PongBackground::initialize()
    {
        gameStarted = false;
        pongState.leftScore = 0;
        pongState.rightScore = 0;
        return true;
    }

    void PongBackground::finalize()
    {
        // Clean up OpenGL resources
        if (glTextureId != 0)
        {
            glDeleteTextures(1, &glTextureId);
            glTextureId = 0;
        }

        if (glFbo != 0)
        {
            glDeleteFramebuffers(1, &glFbo);
            glFbo = 0;
        }

        if (glVao != 0)
        {
            glDeleteVertexArrays(1, &glVao);
            glVao = 0;
        }

        if (glVbo != 0)
        {
            glDeleteBuffers(1, &glVbo);
            glVbo = 0;
        }

        if (glProgram != 0)
        {
            glDeleteProgram(glProgram);
            glProgram = 0;
        }
    }

    void PongBackground::initializeGame(ImVec2 const& size)
    {
        // Initialize paddles
        leftPaddle.y = size.y * 0.5f - pongState.paddleHeight * 0.5f;
        leftPaddle.targetY = leftPaddle.y;
        leftPaddle.flashTime = 0.0f;
        leftPaddle.lastMistakeTime = 0.0f;

        rightPaddle.y = size.y * 0.5f - pongState.paddleHeight * 0.5f;
        rightPaddle.targetY = rightPaddle.y;
        rightPaddle.flashTime = 0.0f;
        rightPaddle.lastMistakeTime = 0.0f;

        // Initialize ball
        resetBall(size);

        gameStarted = true;
    }

    void PongBackground::resetBall(ImVec2 const& size)
    {
        ball.x = size.x * 0.5f - pongState.ballSize * 0.5f;
        ball.y = size.y * 0.5f - pongState.ballSize * 0.5f;

        ball.currentSpeed = ball.baseSpeed;
        ball.hitCount = 0;

        std::uniform_real_distribution<float> angleDist(-0.785f, 0.785f);
        float angle = angleDist(rng);

        std::uniform_int_distribution<int> sideDist(0, 1);
        int side = sideDist(rng);

        float velocityMagnitudeX = ball.currentSpeed * std::cos(angle);
        float velocityMagnitudeY = ball.currentSpeed * std::sin(angle);

        ball.velocityX = (side == 0) ? -velocityMagnitudeX : velocityMagnitudeX;
        ball.velocityY = velocityMagnitudeY;
    }

    void PongBackground::updatePaddleAI(Paddle& paddle, float paddleX, ImVec2 const& size, float deltaTime)
    {
        if (paddle.flashTime > 0.0f)
        {
            paddle.flashTime -= deltaTime;
        }

        float ballCenterY = ball.y + pongState.ballSize * 0.5f;

        std::uniform_real_distribution<float> mistakeDist(0.0f, 1.0f);
        if (mistakeDist(rng) < aiMistakeChance &&
            (animationTime - paddle.lastMistakeTime) > 4.0f)
        {
            paddle.lastMistakeTime = animationTime;
            float subtleOffset = (mistakeDist(rng) < 0.5f) ? -25.0f : 25.0f;
            paddle.targetY = ballCenterY - pongState.paddleHeight * 0.5f + subtleOffset;
        }
        else
        {
            float prediction = ball.velocityY * 0.2f;
            paddle.targetY = ballCenterY - pongState.paddleHeight * 0.5f + prediction;
        }

        float diff = paddle.targetY - paddle.y;
        float deadZone = 3.0f;

        if (std::abs(diff) > deadZone)
        {
            float moveDistance = paddle.speed * deltaTime * aiReactionSpeed;

            if (std::abs(diff) < moveDistance)
            {
                paddle.y = paddle.targetY;
            }
            else
            {
                paddle.y += (diff > 0) ? moveDistance : -moveDistance;
            }
        }

        paddle.y = std::max(0.0f, std::min(paddle.y, size.y - pongState.paddleHeight));
    }

    bool PongBackground::ballPaddleCollision(float ballX, float ballY, float ballSize, float paddleX, float paddleY, float paddleW, float paddleH)
    {
        return ballX < paddleX + paddleW &&
               ballX + ballSize > paddleX &&
               ballY < paddleY + paddleH &&
               ballY + ballSize > paddleY;
    }

    void PongBackground::updateGameLogic(float deltaTime, ImVec2 const& size)
    {
        if (!gameStarted)
        {
            initializeGame(size);
            return;
        }

        // Update paddle AI
        updatePaddleAI(leftPaddle, paddleMargin, size, deltaTime);
        updatePaddleAI(rightPaddle, size.x - paddleMargin - pongState.paddleWidth, size, deltaTime);

        // Update ball position
        ball.x += ball.velocityX * deltaTime;
        ball.y += ball.velocityY * deltaTime;

        // Ball collision with walls
        if (ball.y <= 0.0f || ball.y + pongState.ballSize >= size.y)
        {
            ball.velocityY = -ball.velocityY;
            ball.y = std::max(0.0f, std::min(ball.y, size.y - pongState.ballSize));
        }

        // Ball collision with paddles
        float leftPaddleX = paddleMargin;
        float rightPaddleX = size.x - paddleMargin - pongState.paddleWidth;

        if (ballPaddleCollision(ball.x, ball.y, pongState.ballSize, leftPaddleX, leftPaddle.y, pongState.paddleWidth, pongState.paddleHeight) && ball.velocityX < 0)
        {
            ball.x = leftPaddleX + pongState.paddleWidth;

            float paddleCenterY = leftPaddle.y + pongState.paddleHeight * 0.5f;
            float ballCenterY = ball.y + pongState.ballSize * 0.5f;
            float relativeHitPos = (ballCenterY - paddleCenterY) / (pongState.paddleHeight * 0.5f);
            relativeHitPos = std::max(-1.0f, std::min(1.0f, relativeHitPos));

            float maxAngleRadians = 1.0f;
            float angle = relativeHitPos * maxAngleRadians;

            float minAngleRadians = 0.1f;
            if (std::abs(angle) < minAngleRadians)
            {
                angle = (angle >= 0) ? minAngleRadians : -minAngleRadians;
            }

            std::uniform_real_distribution<float> perturbDist(-0.05f, 0.05f);
            angle += perturbDist(rng);

            ball.hitCount++;
            ball.currentSpeed = std::min(ball.baseSpeed + (ball.hitCount * speedIncreasePerHit), ball.maxSpeed);

            ball.velocityX = ball.currentSpeed * std::cos(angle);
            ball.velocityY = ball.currentSpeed * std::sin(angle);

            leftPaddle.flashTime = 0.2f;
        }

        if (ballPaddleCollision(ball.x, ball.y, pongState.ballSize, rightPaddleX, rightPaddle.y, pongState.paddleWidth, pongState.paddleHeight) && ball.velocityX > 0)
        {
            ball.x = rightPaddleX - pongState.ballSize;

            float paddleCenterY = rightPaddle.y + pongState.paddleHeight * 0.5f;
            float ballCenterY = ball.y + pongState.ballSize * 0.5f;
            float relativeHitPos = (ballCenterY - paddleCenterY) / (pongState.paddleHeight * 0.5f);
            relativeHitPos = std::max(-1.0f, std::min(1.0f, relativeHitPos));

            float maxAngleRadians = 1.0f;
            float angle = relativeHitPos * maxAngleRadians;

            float minAngleRadians = 0.1f;
            if (std::abs(angle) < minAngleRadians)
            {
                angle = (angle >= 0) ? minAngleRadians : -minAngleRadians;
            }

            std::uniform_real_distribution<float> perturbDist(-0.05f, 0.05f);
            angle += perturbDist(rng);

            ball.hitCount++;
            ball.currentSpeed = std::min(ball.baseSpeed + (ball.hitCount * speedIncreasePerHit), ball.maxSpeed);

            ball.velocityX = -ball.currentSpeed * std::cos(angle);
            ball.velocityY = ball.currentSpeed * std::sin(angle);

            rightPaddle.flashTime = 0.2f;
        }

        // Ball goes off screen (scoring)
        if (ball.x < -pongState.ballSize)
        {
            pongState.rightScore++;
            resetBall(size);
        }
        else if (ball.x > size.x)
        {
            pongState.leftScore++;
            resetBall(size);
        }

        // Reset scores if they get too high
        if (pongState.leftScore >= 10 || pongState.rightScore >= 10)
        {
            pongState.leftScore = 0;
            pongState.rightScore = 0;
        }

        // Update shader state
        pongState.leftPaddleY = leftPaddle.y;
        pongState.rightPaddleY = rightPaddle.y;
        pongState.ballX = ball.x;
        pongState.ballY = ball.y;
        pongState.leftFlash = leftPaddle.flashTime;
        pongState.rightFlash = rightPaddle.flashTime;
        pongState.ballSpeed = ball.currentSpeed / ball.baseSpeed;
    }

    void PongBackground::update(ImVec2 const& desiredSize)
    {
        double const now = ImGui::GetTime();
        if (lastUpdateTime == 0.0)
        {
            lastUpdateTime = now;
        }
        float const deltaTime = static_cast<float>(now - lastUpdateTime);
        lastUpdateTime = now;
        animationTime += deltaTime;

        ensureResources(desiredSize);
        updateGameLogic(deltaTime, desiredSize);
    }

    void PongBackground::render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size)
    {
        if (glTextureId == 0 || rtWidth <= 0 || rtHeight <= 0)
        {
            return;
        }

        renderToTexture();

        drawList->AddImage(
            reinterpret_cast<ImTextureID>(static_cast<uint64>(glTextureId)),
            origin,
            ImVec2(origin.x + size.x, origin.y + size.y),
            ImVec2(0, 0),
            ImVec2(1, 1)); // Normal texture coordinates
    }

    void PongBackground::ensureResources(ImVec2 const& desiredSize)
    {
        int width = static_cast<int>(desiredSize.x);
        int height = static_cast<int>(desiredSize.y);

        if (width <= 0 || height <= 0)
        {
            return;
        }

        bool needsResize = (rtWidth != width || rtHeight != height);
        bool needsInit = (glTextureId == 0);

        if (needsInit)
        {
            // Create shader program
            glProgram = Graphics::ShaderUtilities::createProgram(VertexShader, FragmentShader);
            if (glProgram == 0)
            {
                MOSAIC_LOG_ERROR("PongBackground", "Failed to create shader program");
                return;
            }

            // Generate vertex array and buffer for fullscreen quad
            glGenVertexArrays(1, &glVao);
            glGenBuffers(1, &glVbo);

            glBindVertexArray(glVao);
            glBindBuffer(GL_ARRAY_BUFFER, glVbo);

            // FullScreen quad vertices
            float vertices[] = {
                -1.0f, -1.0f, 1.0f, -1.0f, 1.0f, 1.0f, -1.0f, -1.0f, 1.0f, 1.0f, -1.0f, 1.0f};

            glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
            glEnableVertexAttribArray(0);
            glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);

            rtWidth = width;
            rtHeight = height;
        }

        if (needsResize || needsInit)
        {
            // Clean up old resources
            if (glTextureId != 0)
            {
                glDeleteTextures(1, &glTextureId);
                glTextureId = 0;
            }

            if (glFbo != 0)
            {
                glDeleteFramebuffers(1, &glFbo);
                glFbo = 0;
            }

            rtWidth = width;
            rtHeight = height;

            // Create texture
            glGenTextures(1, &glTextureId);
            glBindTexture(GL_TEXTURE_2D, glTextureId);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, rtWidth, rtHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

            // Create FBO
            glGenFramebuffers(1, &glFbo);
            glBindFramebuffer(GL_FRAMEBUFFER, glFbo);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, glTextureId, 0);

            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glBindTexture(GL_TEXTURE_2D, 0);
        }
    }

    void PongBackground::renderToTexture()
    {
        if (glProgram == 0 || glFbo == 0)
        {
            return;
        }

        // Save current OpenGL state
        GLint prevFramebuffer, prevViewport[4];
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFramebuffer);
        glGetIntegerv(GL_VIEWPORT, prevViewport);

        // Set up our framebuffer and viewport
        glBindFramebuffer(GL_FRAMEBUFFER, glFbo);
        glViewport(0, 0, rtWidth, rtHeight);

        // Clear
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        // Use our shader
        glUseProgram(glProgram);

        // Set uniforms
        glUniform2f(glGetUniformLocation(glProgram, "uResolution"), static_cast<float>(rtWidth), static_cast<float>(rtHeight));
        glUniform1f(glGetUniformLocation(glProgram, "uTime"), animationTime);
        glUniform1f(glGetUniformLocation(glProgram, "uLeftPaddleY"), pongState.leftPaddleY);
        glUniform1f(glGetUniformLocation(glProgram, "uRightPaddleY"), pongState.rightPaddleY);
        glUniform1f(glGetUniformLocation(glProgram, "uBallX"), pongState.ballX);
        glUniform1f(glGetUniformLocation(glProgram, "uBallY"), pongState.ballY);
        glUniform1f(glGetUniformLocation(glProgram, "uBallSize"), pongState.ballSize);
        glUniform1f(glGetUniformLocation(glProgram, "uPaddleWidth"), pongState.paddleWidth);
        glUniform1f(glGetUniformLocation(glProgram, "uPaddleHeight"), pongState.paddleHeight);
        glUniform1f(glGetUniformLocation(glProgram, "uLeftFlash"), pongState.leftFlash);
        glUniform1f(glGetUniformLocation(glProgram, "uRightFlash"), pongState.rightFlash);
        glUniform1f(glGetUniformLocation(glProgram, "uBallSpeed"), pongState.ballSpeed);
        glUniform1i(glGetUniformLocation(glProgram, "uLeftScore"), pongState.leftScore);
        glUniform1i(glGetUniformLocation(glProgram, "uRightScore"), pongState.rightScore);
        glUniform1f(glGetUniformLocation(glProgram, "uPaddleMargin"), paddleMargin);

        // Render fullscreen quad
        glBindVertexArray(glVao);
        glDrawArrays(GL_TRIANGLES, 0, 6);

        // Restore OpenGL state
        glBindVertexArray(0);
        glUseProgram(0);
        glBindFramebuffer(GL_FRAMEBUFFER, prevFramebuffer);
        glViewport(prevViewport[0], prevViewport[1], prevViewport[2], prevViewport[3]);
    }
}
