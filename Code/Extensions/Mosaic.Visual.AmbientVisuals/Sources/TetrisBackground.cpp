#include "TetrisBackground.hpp"

#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/Graphics/GraphicsUtilities.hpp"

#include <array>
#include <random>

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(TetrisBackgroundProvider)

    namespace
    {
        constexpr char const* kVS = R"(
            #version 150
            in vec2 aPos; out vec2 vUV; void main(){ vUV = aPos*0.5+0.5; gl_Position = vec4(aPos,0,1);} 
        )";

        constexpr char const* kFS = R"(
            #version 150
            in vec2 vUV; out vec4 FragColor;
            uniform vec2 uResolution;
            uniform int uCols; uniform int uRows;
            uniform float uPad; // pixels inside each cell
            uniform sampler2D uBoardTex; // board state encoded in RGBA8
            uniform float uGameOver;      // 0.0 normal, 1.0 during game over feedback

            // Maintain aspect ratio: compute board render rect centered in screen
            void computeBoardRect(out vec2 origin, out vec2 size)
            {
                float boardAspect = float(uCols) / float(uRows);
                float screenAspect = uResolution.x / uResolution.y;
                if (screenAspect > boardAspect)
                {
                    size = vec2(uResolution.y * boardAspect, uResolution.y);
                }
                else
                {
                    size = vec2(uResolution.x, uResolution.x / boardAspect);
                }
                origin = 0.5 * (uResolution - size);
            }

            vec4 colorForId(int id)
            {
                if (id == 1) return vec4(0.00, 0.75, 1.00, 1.0); // I
                if (id == 2) return vec4(0.00, 0.45, 0.95, 1.0); // J
                if (id == 3) return vec4(0.95, 0.60, 0.00, 1.0); // L
                if (id == 4) return vec4(0.95, 0.90, 0.00, 1.0); // O
                if (id == 5) return vec4(0.00, 0.85, 0.25, 1.0); // S
                if (id == 6) return vec4(0.85, 0.00, 0.25, 1.0); // Z
                if (id == 7) return vec4(0.65, 0.20, 0.95, 1.0); // T
                return vec4(0.10, 0.10, 0.12, 1.0);
            }

            void main(){
                vec2 R = uResolution;
                vec2 origin, size;
                computeBoardRect(origin, size);
                vec2 px = vUV * R;

                // Outside board: draw background only, no grid
                if (px.x < origin.x || px.y < origin.y || px.x > origin.x + size.x || px.y > origin.y + size.y)
                {
                    FragColor = vec4(0.02, 0.02, 0.035, 1.0);
                    return;
                }

                vec2 local = px - origin;
                float cellW = size.x / float(uCols);
                float cellH = size.y / float(uRows);
                int cx = int(floor(local.x / cellW));
                int cy = int(floor(local.y / cellH));
                cx = clamp(cx, 0, uCols-1);
                cy = clamp(cy, 0, uRows-1);

                vec2 texel = vec2((float(cx) + 0.5) / float(uCols), (float(cy) + 0.5) / float(uRows));
                vec4 data = texture(uBoardTex, texel);
                int id = int(round(data.r * 255.0));

                vec3 bg = vec3(0.02, 0.02, 0.035);

                if (id == 0)
                {
                    FragColor = vec4(bg, 1.0);
                    return;
                }

                // Block style: beveled body with subtle outline
                vec2 inCell = vec2(local.x - float(cx) * cellW, local.y - float(cy) * cellH);
                float pad = uPad;
                vec2 innerMin = vec2(pad);
                vec2 innerMax = vec2(cellW - pad, cellH - pad);
                float inside = step(innerMin.x, inCell.x) * step(innerMin.y, inCell.y) * step(inCell.x, innerMax.x) * step(inCell.y, innerMax.y);

                // Outline width in pixels
                float outline = 1.0;
                float inOutline = step(innerMin.x - outline, inCell.x) * step(innerMin.y - outline, inCell.y) * step(inCell.x, innerMax.x + outline) * step(inCell.y, innerMax.y + outline);
                float isOutline = max(inOutline - inside, 0.0);

                vec4 base = colorForId(id);
                // Bevel lighting
                float nx = (inCell.x - cellW * 0.5) / cellW;
                float ny = (inCell.y - cellH * 0.5) / cellH;
                float light = clamp(0.5 - 0.6 * nx + 0.8 * ny, 0.0, 1.0);
                vec3 body = mix(base.rgb * 0.85, base.rgb, light);
                vec3 outlineCol = base.rgb * 0.45;

                // Flash red tint when game over
                float flash = uGameOver * 1.0;
                vec3 color = mix(bg, body, inside);
                color = mix(color, outlineCol, isOutline);
                color = mix(color, vec3(0.85, 0.15, 0.15), flash * inside);
                FragColor = vec4(color, 1.0);
            }
        )";

        // 7 tetrominoes x 4 rotations x 4 cells (x,y)
        // Each piece defined as 4 (x,y) offsets from piece origin
        // Order: I, J, L, O, S, Z, T
        // Rotations are 0,1,2,3
        constexpr int TetrominoShapes[7][4][8] = {
            // I
            {{0, 0, 1, 0, 2, 0, 3, 0}, {2, -1, 2, 0, 2, 1, 2, 2}, {0, 1, 1, 1, 2, 1, 3, 1}, {1, -1, 1, 0, 1, 1, 1, 2}},
            // J
            {{0, 0, 0, 1, 1, 1, 2, 1}, {1, 0, 2, 0, 1, 1, 1, 2}, {0, 0, 1, 0, 2, 0, 2, 1}, {1, 0, 1, 1, 0, 2, 1, 2}},
            // L
            {{2, 0, 0, 1, 1, 1, 2, 1}, {1, 0, 1, 1, 1, 2, 2, 2}, {0, 0, 1, 0, 2, 0, 0, 1}, {0, 0, 1, 0, 1, 1, 1, 2}},
            // O
            {{1, 0, 2, 0, 1, 1, 2, 1}, {1, 0, 2, 0, 1, 1, 2, 1}, {1, 0, 2, 0, 1, 1, 2, 1}, {1, 0, 2, 0, 1, 1, 2, 1}},
            // S
            {{1, 0, 2, 0, 0, 1, 1, 1}, {1, 0, 1, 1, 2, 1, 2, 2}, {1, 1, 2, 1, 0, 2, 1, 2}, {0, 0, 0, 1, 1, 1, 1, 2}},
            // Z
            {{0, 0, 1, 0, 1, 1, 2, 1}, {2, 0, 1, 1, 2, 1, 1, 2}, {0, 1, 1, 1, 1, 2, 2, 2}, {1, 0, 0, 1, 1, 1, 0, 2}},
            // T
            {{1, 0, 0, 1, 1, 1, 2, 1}, {1, 0, 1, 1, 2, 1, 1, 2}, {0, 1, 1, 1, 2, 1, 1, 2}, {1, 0, 0, 1, 1, 1, 1, 2}},
        };

        std::mt19937& rng()
        {
            static std::mt19937 gen{std::random_device{}()};
            return gen;
        }
    }

    int const* TetrisBackground::getShape(int shapeIndex, int rotation)
    {
        int s = shapeIndex % 7;
        int r = rotation & 3;
        return &TetrominoShapes[s][r][0];
    }

    bool TetrisBackground::initialize()
    {
        resetBoard();
        spawnPiece();
        initialized = true;
        return true;
    }

    void TetrisBackground::finalize()
    {
        if (glBoardTex != 0)
        {
            GLuint id = glBoardTex;
            glDeleteTextures(1, &id);
            glBoardTex = 0;
        }

        if (glTextureId != 0)
        {
            GLuint id = glTextureId;
            glDeleteTextures(1, &id);
            glTextureId = 0;
        }

        if (glFbo != 0)
        {
            GLuint id = glFbo;
            glDeleteFramebuffers(1, &id);
            glFbo = 0;
        }

        if (glProgram != 0)
        {
            glDeleteProgram(glProgram);
            glProgram = 0;
        }

        if (glVao != 0)
        {
            GLuint id = glVao;
            glDeleteVertexArrays(1, &id);
            glVao = 0;
        }

        if (glVbo != 0)
        {
            GLuint id = glVbo;
            glDeleteBuffers(1, &id);
            glVbo = 0;
        }
        rtWidth = rtHeight = 0;
    }

    void TetrisBackground::ensureResources(ImVec2 const& desiredSize)
    {
        int w = std::max(8, static_cast<int>(desiredSize.x));
        int h = std::max(8, static_cast<int>(desiredSize.y));
        bool needCreate = (glTextureId == 0) || (glFbo == 0) || (rtWidth != w) || (rtHeight != h);

        if (glProgram == 0 && !shaderCompileTried)
        {
            shaderCompileTried = true;
            glProgram = Graphics::ShaderUtilities::createProgram(kVS, kFS);
        }

        if (needCreate)
        {
            if (glTextureId != 0)
            {
                glDeleteTextures(1, &glTextureId);
            }

            if (glFbo != 0)
            {
                glDeleteFramebuffers(1, &glFbo);
            }

            glGenTextures(1, &glTextureId);
            glBindTexture(GL_TEXTURE_2D, glTextureId);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
            glBindTexture(GL_TEXTURE_2D, 0);

            glGenFramebuffers(1, &glFbo);
            glBindFramebuffer(GL_FRAMEBUFFER, glFbo);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, glTextureId, 0);
            glBindFramebuffer(GL_FRAMEBUFFER, 0);

            if (glVao == 0)
            {
                float verts[] = {-1, -1, 3, -1, -1, 3};
                glGenVertexArrays(1, &glVao);
                glGenBuffers(1, &glVbo);
                glBindVertexArray(glVao);
                glBindBuffer(GL_ARRAY_BUFFER, glVbo);
                glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);
                glEnableVertexAttribArray(0);
                glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
                glBindVertexArray(0);
                glBindBuffer(GL_ARRAY_BUFFER, 0);
            }

            rtWidth = w;
            rtHeight = h;
        }
    }

    void TetrisBackground::resetBoard()
    {
        for (int r = 0; r < BoardRows; ++r)
        {
            for (int c = 0; c < BoardColumns; ++c)
            {
                board[static_cast<size_t>(r)][static_cast<size_t>(c)] = 0;
            }
        }
    }

    void TetrisBackground::spawnPiece()
    {
        std::uniform_int_distribution<int> dist(0, 6);
        piece.shapeIndex = dist(rng());
        piece.rotation = 0;
        piece.x = 3;
        piece.y = -1;
        hasPlan = false;
        // If spawn collides immediately, trigger game over state
        if (!canMove(0, 1, piece.rotation) && !canMove(0, 0, piece.rotation))
        {
            gameOver = true;
            gameOverTimer = 0.0f;
        }
    }

    bool TetrisBackground::canMove(int dx, int dy, int nextRotation) const
    {
        int const* pts = getShape(piece.shapeIndex, nextRotation);
        for (int i = 0; i < 4; ++i)
        {
            int px = piece.x + dx + pts[i * 2 + 0];
            int py = piece.y + dy + pts[i * 2 + 1];
            if (px < 0 || px >= BoardColumns)
                return false;
            if (py >= BoardRows)
                return false;
            if (py >= 0 && board[static_cast<size_t>(py)][static_cast<size_t>(px)] != 0)
                return false;
        }
        return true;
    }

    void TetrisBackground::lockPiece()
    {
        int const* pts = getShape(piece.shapeIndex, piece.rotation);
        for (int i = 0; i < 4; ++i)
        {
            int px = piece.x + pts[i * 2 + 0];
            int py = piece.y + pts[i * 2 + 1];
            if (py >= 0 && py < BoardRows && px >= 0 && px < BoardColumns)
            {
                board[static_cast<size_t>(py)][static_cast<size_t>(px)] = piece.shapeIndex + 1;
            }
        }
        clearFullLines();
        spawnPiece();
    }

    void TetrisBackground::clearFullLines()
    {
        for (int r = BoardRows - 1; r >= 0; --r)
        {
            bool full = true;

            for (int c = 0; c < BoardColumns; ++c)
            {
                if (board[static_cast<size_t>(r)][static_cast<size_t>(c)] == 0)
                {
                    full = false;
                    break;
                }
            }

            if (full)
            {
                for (int rr = r; rr > 0; --rr)
                {
                    for (int c = 0; c < BoardColumns; ++c)
                    {
                        board[static_cast<size_t>(rr)][static_cast<size_t>(c)] = board[static_cast<size_t>(rr - 1)][static_cast<size_t>(c)];
                    }
                }
                for (int c = 0; c < BoardColumns; ++c)
                {
                    board[0][static_cast<size_t>(c)] = 0;
                }
                ++r; // re-check same row after collapse
            }
        }
    }

    void TetrisBackground::rotatePiece()
    {
        int nextRot = (piece.rotation + 1) & 3;
        if (canMove(0, 0, nextRot))
        {
            piece.rotation = nextRot;
            return;
        }

        if (canMove(-1, 0, nextRot))
        {
            piece.x -= 1;
            piece.rotation = nextRot;
            return;
        }

        if (canMove(1, 0, nextRot))
        {
            piece.x += 1;
            piece.rotation = nextRot;
            return;
        }
    }

    bool TetrisBackground::canFitAt(int testRotation, int testX, int testY) const
    {
        int const* pts = getShape(piece.shapeIndex, testRotation);
        for (int i = 0; i < 4; ++i)
        {
            int px = testX + pts[i * 2 + 0];
            int py = testY + pts[i * 2 + 1];
            if (px < 0 || px >= BoardColumns || py >= BoardRows)
            {
                return false;
            }

            if (py >= 0 && board[static_cast<size_t>(py)][static_cast<size_t>(px)] != 0)
            {
                return false;
            }
        }
        return true;
    }

    int TetrisBackground::computeDropYFor(int testRotation, int testX) const
    {
        int y = -2;
        while (canFitAt(testRotation, testX, y + 1))
        {
            y++;
        }
        return y;
    }

    int TetrisBackground::evaluatePlacement(int testRotation, int testX) const
    {
        int y = computeDropYFor(testRotation, testX);
        if (y < -1)
        {
            return -1000000; // invalid
        }

        // Heuristic: prefer lower final height, fewer holes created, more lines cleared
        int score = 0;
        score -= (y + 1) * 10;

        // Simulate placement on a scratch buffer (limited neighborhood)
        int tmp[BoardRows][BoardColumns];
        for (int r = 0; r < BoardRows; ++r)
        {
            for (int c = 0; c < BoardColumns; ++c)
            {
                tmp[r][c] = board[static_cast<size_t>(r)][static_cast<size_t>(c)];
            }
        }

        int const* pts = getShape(piece.shapeIndex, testRotation);
        for (int i = 0; i < 4; ++i)
        {
            int px = testX + pts[i * 2 + 0];
            int py = y + pts[i * 2 + 1];
            if (py >= 0 && py < BoardRows)
            {
                tmp[py][px] = piece.shapeIndex + 1;
            }
        }

        // Count holes: empty cells that have a block above in same column
        int holes = 0;
        for (int c = 0; c < BoardColumns; ++c)
        {
            bool seenBlock = false;

            for (int r = 0; r < BoardRows; ++r)
            {
                if (tmp[r][c] != 0)
                {
                    seenBlock = true;
                }
                else if (seenBlock)
                {
                    holes++;
                }
            }
        }
        score -= holes * 200;

        // Lines cleared
        int cleared = 0;
        for (int r = 0; r < BoardRows; ++r)
        {
            bool full = true;

            for (int c = 0; c < BoardColumns; ++c)
            {
                if (tmp[r][c] == 0)
                {
                    full = false;
                    break;
                }
            }

            if (full)
            {
                cleared++;
            }
        }
        score += cleared * 1000;

        return score;
    }

    void TetrisBackground::computePlacementPlan()
    {
        int bestScore = -10000000;
        int bestX = piece.x;
        int bestR = piece.rotation;
        for (int r = 0; r < 4; ++r)
        {
            for (int x = -2; x < BoardColumns + 2; ++x)
            {
                int score = evaluatePlacement(r, x);
                if (score > bestScore)
                {
                    bestScore = score;
                    bestX = x;
                    bestR = r;
                }
            }
        }
        targetX = bestX;
        targetRotation = bestR;
        hasPlan = true;
    }

    void TetrisBackground::update(ImVec2 const& desiredSize)
    {
        ensureResources(desiredSize);

        double const now = ImGui::GetTime();
        if (lastUpdateTime == 0.0)
        {
            lastUpdateTime = now;
        }
        float dt = static_cast<float>(now - lastUpdateTime);
        lastUpdateTime = now;

        if (!initialized)
        {
            return;
        }

        // Live settings (faster defaults)
        dropInterval = std::max(0.02f, ExtensionSettings::get<float>("tetris.dropInterval"));
        horizontalStepInterval = std::max(0.01f, ExtensionSettings::get<float>("tetris.horizontalStepInterval"));

        if (gameOver)
        {
            gameOverTimer += dt;
            // Short feedback window before reset
            float const delay = ExtensionSettings::get<float>("tetris.gameOverDelay");
            if (gameOverTimer >= delay)
            {
                resetBoard();
                gameOver = false;
                spawnPiece();
            }
            renderToTexture();
            return;
        }

        dropAccumulator += dt;
        horizontalAccumulator += dt;

        // Soft auto-rotate sometimes for visual interest
        static float rotateTimer = 0.0f;
        rotateTimer += dt;
        if (rotateTimer > 3.0f)
        {
            rotatePiece();
            rotateTimer = 0.0f;
        }

        if (!hasPlan)
        {
            computePlacementPlan();
        }

        // Rotate toward target rotation quickly
        if (piece.rotation != targetRotation && canMove(0, 0, targetRotation))
        {
            piece.rotation = targetRotation;
        }

        // Horizontal motion toward target X with throttling
        while (horizontalAccumulator >= horizontalStepInterval)
        {
            horizontalAccumulator -= horizontalStepInterval;
            if (piece.x < targetX)
            {
                if (canMove(1, 0, piece.rotation))
                {
                    piece.x += 1;
                }
            }
            else if (piece.x > targetX)
            {
                if (canMove(-1, 0, piece.rotation))
                {
                    piece.x -= 1;
                }
            }
        }

        while (dropAccumulator >= dropInterval)
        {
            dropAccumulator -= dropInterval;
            if (canMove(0, 1, piece.rotation))
            {
                piece.y += 1;
            }
            else
            {
                if (piece.y < 0)
                {
                    // Leave the blocking piece at top; enter game over feedback
                    lockPiece();
                    gameOver = true;
                    gameOverTimer = 0.0f;
                }
                else
                {
                    lockPiece();
                }
                hasPlan = false;
            }
        }

        renderToTexture();
    }

    void TetrisBackground::render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size)
    {
        if (drawList == nullptr || glTextureId == 0 || rtWidth == 0 || rtHeight == 0)
        {
            return;
        }
        ImVec2 p0 = origin;
        ImVec2 p1(origin.x + size.x, origin.y + size.y);
        drawList->AddImage(reinterpret_cast<void*>(static_cast<intptr_t>(glTextureId)), p0, p1);
    }

    void TetrisBackground::renderToTexture()
    {
        if (glFbo == 0 || glProgram == 0)
        {
            return;
        }

        // Ensure persistent board texture
        if (glBoardTex == 0)
        {
            glGenTextures(1, &glBoardTex);
            glBindTexture(GL_TEXTURE_2D, glBoardTex);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, BoardColumns, BoardRows, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        }
        glBindTexture(GL_TEXTURE_2D, glBoardTex);

        std::array<unsigned char, BoardColumns * BoardRows * 4> pixels{};

        for (int r = 0; r < BoardRows; ++r)
        {
            for (int c = 0; c < BoardColumns; ++c)
            {
                int idx = (r * BoardColumns + c) * 4;
                int id = board[static_cast<size_t>(r)][static_cast<size_t>(c)];
                pixels[idx + 0] = static_cast<unsigned char>(id);
                pixels[idx + 1] = 0;
                pixels[idx + 2] = 0;
                pixels[idx + 3] = 255;
            }
        }
        // Overlay active piece into buffer
        int const* pts = getShape(piece.shapeIndex, piece.rotation);
        for (int i = 0; i < 4; ++i)
        {
            int px = piece.x + pts[i * 2 + 0];
            int py = piece.y + pts[i * 2 + 1];
            if (px >= 0 && px < BoardColumns && py >= 0 && py < BoardRows)
            {
                int idx = (py * BoardColumns + px) * 4;
                pixels[idx + 0] = static_cast<unsigned char>(piece.shapeIndex + 1);
            }
        }
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, BoardColumns, BoardRows, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());

        GLint prevFbo = 0;
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFbo);
        GLint viewport[4];
        glGetIntegerv(GL_VIEWPORT, viewport);

        glBindFramebuffer(GL_FRAMEBUFFER, glFbo);
        glViewport(0, 0, rtWidth, rtHeight);
        glDisable(GL_BLEND);
        glUseProgram(glProgram);

        int locRes = glGetUniformLocation(glProgram, "uResolution");
        if (locRes >= 0)
        {
            glUniform2f(locRes, static_cast<float>(rtWidth), static_cast<float>(rtHeight));
        }
        int locCols = glGetUniformLocation(glProgram, "uCols");
        if (locCols >= 0)
        {
            glUniform1i(locCols, BoardColumns);
        }
        int locRows = glGetUniformLocation(glProgram, "uRows");
        if (locRows >= 0)
        {
            glUniform1i(locRows, BoardRows);
        }
        int locPad = glGetUniformLocation(glProgram, "uPad");
        if (locPad >= 0)
        {
            glUniform1f(locPad, blockPadding);
        }
        int locGameOver = glGetUniformLocation(glProgram, "uGameOver");
        if (locGameOver >= 0)
        {
            glUniform1f(locGameOver, gameOver ? 1.0f : 0.0f);
        }

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, glBoardTex);
        int locBoard = glGetUniformLocation(glProgram, "uBoardTex");
        if (locBoard >= 0)
        {
            glUniform1i(locBoard, 0);
        }

        glBindVertexArray(glVao);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glBindVertexArray(0);

        glUseProgram(0);
        glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(prevFbo));
        glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);

        // keep glBoardTex alive for reuse
    }
}
