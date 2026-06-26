#include "MazeBackground.hpp"

#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/MathUtilities.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/Graphics/GraphicsUtilities.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/UI/ImageCache.hpp"

#include <algorithm>
#include <random>

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(MazeBackgroundProvider)
    namespace
    {
        // 3D shaders but with simple geometry test
        constexpr char const* VertexShader = R"(
            #version 330 core
            layout(location = 0) in vec3 aPos;
            layout(location = 1) in vec2 aTexCoord;
            layout(location = 2) in vec3 aNormal;
            
            uniform mat4 uProjection;
            uniform mat4 uView;
            uniform mat4 uModel;
            
            out vec2 vTexCoord;
            out vec3 vNormal;
            out vec3 vWorldPos;
            
            void main()
            {
                vec4 worldPos = uModel * vec4(aPos, 1.0);
                vWorldPos = worldPos.xyz;
                vTexCoord = aTexCoord;
                vNormal = mat3(uModel) * aNormal;
                gl_Position = uProjection * uView * worldPos;
            }
        )";

        constexpr char const* FragmentShader = R"(
            #version 330 core
            in vec2 vTexCoord;
            in vec3 vNormal;
            in vec3 vWorldPos;
            
            uniform sampler2D uTexture;
            uniform vec3 uCameraPos;
            
            out vec4 FragColor;
            
            void main()
            {
                vec3 color = texture(uTexture, vTexCoord).rgb;
                
                // Simple directional lighting (static, like original screensaver)
                vec3 lightDir = normalize(vec3(0.3, -0.7, -0.6));
                float diff = max(dot(normalize(vNormal), -lightDir), 0.0);
                float ambient = 0.3;
                float lighting = ambient + diff * 0.7;
                
                color = color * lighting;
                
                // Subtle fog effect for depth
                float distance = length(vWorldPos - uCameraPos);
                float fogStart = 5.0;
                float fogEnd = 25.0;
                float fogFactor = clamp((fogEnd - distance) / (fogEnd - fogStart), 0.0, 1.0);
                vec3 fogColor = vec3(0.08, 0.08, 0.12); // Dark blue-gray fog
                
                color = mix(fogColor, color, fogFactor);
                FragColor = vec4(color, 1.0);
            }
        )";

        /// @brief Creates a matrix for perspective projection
        Array<float, 16> createPerspectiveMatrix(float fov, float aspect, float nearPlane, float farPlane)
        {
            float f = 1.0f / std::tan(fov * 0.5f);
            Array<float, 16> matrix = {};
            matrix[0] = f / aspect;
            matrix[5] = f;
            matrix[10] = (farPlane + nearPlane) / (nearPlane - farPlane);
            matrix[11] = -1.0f;
            matrix[14] = (2.0f * farPlane * nearPlane) / (nearPlane - farPlane);
            return matrix;
        }

        /// @brief Creates a view matrix looking from eye position to target
        Array<float, 16> createViewMatrix(float eyeX, float eyeY, float eyeZ, float targetX, float targetY, float targetZ)
        {
            // Forward vector (from eye to target)
            float fx = targetX - eyeX;
            float fy = targetY - eyeY;
            float fz = targetZ - eyeZ;
            float flen = std::sqrt(fx * fx + fy * fy + fz * fz);
            fx /= flen;
            fy /= flen;
            fz /= flen;

            // Right vector (cross product of forward and up)
            float rx = fz; // Cross with (0,1,0) up vector
            float ry = 0.0f;
            float rz = -fx;
            float rlen = std::sqrt(rx * rx + rz * rz);
            if (rlen > 0.0f)
            {
                rx /= rlen;
                rz /= rlen;
            }

            // Up vector (cross product of right and forward)
            float ux = ry * fz - rz * fy;
            float uy = rz * fx - rx * fz;
            float uz = rx * fy - ry * fx;

            Array<float, 16> matrix = {};
            matrix[0] = rx;
            matrix[1] = ux;
            matrix[2] = -fx;
            matrix[3] = 0.0f;
            matrix[4] = ry;
            matrix[5] = uy;
            matrix[6] = -fy;
            matrix[7] = 0.0f;
            matrix[8] = rz;
            matrix[9] = uz;
            matrix[10] = -fz;
            matrix[11] = 0.0f;
            matrix[12] = -(rx * eyeX + ry * eyeY + rz * eyeZ);
            matrix[13] = -(ux * eyeX + uy * eyeY + uz * eyeZ);
            matrix[14] = -(-fx * eyeX - fy * eyeY - fz * eyeZ);
            matrix[15] = 1.0f;
            return matrix;
        }
    }

    bool MazeBackground::initialize()
    {
        return true;
    }

    void MazeBackground::finalize()
    {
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

        // Texture resources are managed by ImageCache, no manual cleanup needed
        floorTexture = nullptr;
        ceilingTexture = nullptr;
        wallTexture = nullptr;
    }

    void MazeBackground::update(ImVec2 const& desiredSize)
    {
        ensureResources(desiredSize);
        updateCamera();
    }

    void MazeBackground::render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size)
    {
        if (glTextureId == 0 || rtWidth <= 0 || rtHeight <= 0)
        {
            return;
        }

        renderToTexture();

        ImDrawList* bgDrawList = ImGui::GetBackgroundDrawList();
        bgDrawList->AddImage(
            reinterpret_cast<ImTextureID>(static_cast<uint64>(glTextureId)),
            origin,
            ImVec2(origin.x + size.x, origin.y + size.y),
            ImVec2(0, 0),
            ImVec2(1, 1));
    }

    void MazeBackground::ensureResources(ImVec2 const& desiredSize)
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
            loadTextures();
            generateMaze();

            // Set camera to start in tunnel, facing down the corridor
            cameraX = 0.0f;     // Center of tunnel
            cameraZ = -40.0f;   // Start at back of tunnel
            cameraAngle = 0.0f; // Face straight down the tunnel

            // Create shader program
            glProgram = Graphics::ShaderUtilities::createProgram(VertexShader, FragmentShader);
            if (glProgram == 0)
            {
                MOSAIC_LOG_ERROR("MazeBackground", "Failed to create shader program");
                return;
            }

            // Generate vertex array and buffer for geometry
            glGenVertexArrays(1, &glVao);
            glGenBuffers(1, &glVbo);

            rtWidth = width;
            rtHeight = height;
        }

        if (needsResize && glTextureId != 0)
        {
            GLuint id = glTextureId;
            glDeleteTextures(1, &id);
            glTextureId = 0;
        }

        if (needsResize && glFbo != 0)
        {
            GLuint id = glFbo;
            glDeleteFramebuffers(1, &id);
            glFbo = 0;
        }

        if (glTextureId == 0)
        {
            glGenTextures(1, &glTextureId);
            glBindTexture(GL_TEXTURE_2D, glTextureId);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        }

        if (glFbo == 0)
        {
            glGenFramebuffers(1, &glFbo);
            glBindFramebuffer(GL_FRAMEBUFFER, glFbo);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, glTextureId, 0);

            unsigned int depthBuffer;
            glGenRenderbuffers(1, &depthBuffer);
            glBindRenderbuffer(GL_RENDERBUFFER, depthBuffer);
            glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depthBuffer);

            if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            {
                MOSAIC_LOG_ERROR("MazeBackground", "Framebuffer not complete");
            }

            glBindFramebuffer(GL_FRAMEBUFFER, 0);
        }

        rtWidth = width;
        rtHeight = height;
    }

    void MazeBackground::loadTextures()
    {
        // Try to get ImageCache from ServiceContainer
        if (auto* imageCache = tryGetService<ImageCache>())
        {
            // Load textures from the binary output Images/ folder
            floorTexture = imageCache->getImage("Images/Maze/floor.png");
            ceilingTexture = imageCache->getImage("Images/Maze/ceiling.png");
            wallTexture = imageCache->getImage("Images/Maze/wall.png");
        }

        if (!floorTexture)
        {
            MOSAIC_LOG_WARNING("MazeBackground", "Could not load floor.png");
        }

        if (!ceilingTexture)
        {
            MOSAIC_LOG_WARNING("MazeBackground", "Could not load ceiling.png ");
        }

        if (!wallTexture)
        {
            MOSAIC_LOG_WARNING("MazeBackground", "Could not load wall.png");
        }
    }

    void MazeBackground::generateMaze()
    {
        // Initialize maze with all walls
        for (int x = 0; x < MazeWidth; ++x)
        {
            for (int y = 0; y < MazeHeight; ++y)
            {
                maze[x][y] = MazeCell{true, true, true, true}; // All walls initially
            }
        }

        // Create a clear cross-shaped corridor pattern
        int centerX = MazeWidth / 2;
        int centerY = MazeHeight / 2;

        // Main horizontal corridor across the middle
        for (int x = 3; x < MazeWidth - 3; ++x)
        {
            maze[x][centerY].topWall = false;
            maze[x][centerY].bottomWall = false;
            maze[x][centerY].leftWall = false;
            maze[x][centerY].rightWall = false;
        }

        // Main vertical corridor across the middle
        for (int y = 3; y < MazeHeight - 3; ++y)
        {
            maze[centerX][y].topWall = false;
            maze[centerX][y].bottomWall = false;
            maze[centerX][y].leftWall = false;
            maze[centerX][y].rightWall = false;
        }

        // Add a few branching corridors
        for (int x = 5; x < 16; x += 3)
        {
            for (int y = centerY - 2; y <= centerY + 2; ++y)
            {
                maze[x][y].topWall = false;
                maze[x][y].bottomWall = false;
                maze[x][y].leftWall = false;
                maze[x][y].rightWall = false;
            }
        }
    }

    void MazeBackground::generateMazeRecursive(int x, int y, Vector<Vector<bool>>& visited)
    {
        visited[x][y] = true;

        // Create list of unvisited neighbors
        Vector<std::pair<int, int>> neighbors;

        if (x > 1 && !visited[x - 2][y])
            neighbors.append({x - 2, y});
        if (x < MazeWidth - 2 && !visited[x + 2][y])
            neighbors.append({x + 2, y});
        if (y > 1 && !visited[x][y - 2])
            neighbors.append({x, y - 2});
        if (y < MazeHeight - 2 && !visited[x][y + 2])
            neighbors.append({x, y + 2});

        // Shuffle neighbors randomly
        std::random_device rd;
        std::mt19937 g(rd());
        std::shuffle(neighbors.begin(), neighbors.end(), g);

        for (auto const& [nx, ny] : neighbors)
        {
            if (!visited[nx][ny])
            {
                // Remove wall between current cell and neighbor
                int wx = (x + nx) / 2;
                int wy = (y + ny) / 2;

                if (nx < x)
                    maze[x][y].leftWall = false;
                else if (nx > x)
                    maze[x][y].rightWall = false;
                else if (ny < y)
                    maze[x][y].topWall = false;
                else if (ny > y)
                    maze[x][y].bottomWall = false;

                if (nx < x)
                    maze[nx][ny].rightWall = false;
                else if (nx > x)
                    maze[nx][ny].leftWall = false;
                else if (ny < y)
                    maze[nx][ny].bottomWall = false;
                else if (ny > y)
                    maze[nx][ny].topWall = false;

                generateMazeRecursive(nx, ny, visited);
            }
        }
    }

    void MazeBackground::updateCamera()
    {
        double currentTime = ImGui::GetTime();
        if (lastUpdateTime == 0.0)
        {
            lastUpdateTime = currentTime;
            return;
        }

        float deltaTime = static_cast<float>(currentTime - lastUpdateTime);
        lastUpdateTime = currentTime;

        // Get movement speed from settings
        float moveSpeed = cameraSpeed;
        moveSpeed = ExtensionSettings::get<float>("maze.speed");

        // Walk forward down the tunnel like original screensaver
        // Now camera faces +Z direction (90 degrees) and moves +Z direction
        cameraZ += moveSpeed * deltaTime;

        // Reset camera position if we go too far
        if (cameraZ > 50.0f)
        {
            cameraZ = -50.0f; // Loop back to start
        }

        // Gentle side-to-side drift like original
        static float driftTimer = 0.0f;
        driftTimer += deltaTime;
        cameraX = std::sin(driftTimer * 0.5f) * 0.05f;
    }

    Vector<float> MazeBackground::generateMazeGeometry()
    {
        Vector<float> wallVertices, floorVertices, ceilingVertices;
        constexpr float wallHeight = 1.0f;
        constexpr float tunnelWidth = 0.8f;    // Much narrower corridor
        constexpr float tunnelLength = 100.0f; // Long tunnel

        // Create a simple straight tunnel
        for (float z = -tunnelLength; z < tunnelLength; z += 2.0f)
        {
            // Floor
            addQuad(floorVertices,
                    -tunnelWidth,
                    0.0f,
                    z,
                    tunnelWidth,
                    0.0f,
                    z,
                    tunnelWidth,
                    0.0f,
                    z + 2.0f,
                    -tunnelWidth,
                    0.0f,
                    z + 2.0f,
                    0.0f,
                    1.0f,
                    0.0f);

            // Ceiling
            addQuad(ceilingVertices,
                    -tunnelWidth,
                    wallHeight,
                    z + 2.0f,
                    tunnelWidth,
                    wallHeight,
                    z + 2.0f,
                    tunnelWidth,
                    wallHeight,
                    z,
                    -tunnelWidth,
                    wallHeight,
                    z,
                    0.0f,
                    -1.0f,
                    0.0f);

            // Left wall
            addQuad(wallVertices,
                    -tunnelWidth,
                    0.0f,
                    z + 2.0f,
                    -tunnelWidth,
                    0.0f,
                    z,
                    -tunnelWidth,
                    wallHeight,
                    z,
                    -tunnelWidth,
                    wallHeight,
                    z + 2.0f,
                    1.0f,
                    0.0f,
                    0.0f);

            // Right wall
            addQuad(wallVertices,
                    tunnelWidth,
                    0.0f,
                    z,
                    tunnelWidth,
                    0.0f,
                    z + 2.0f,
                    tunnelWidth,
                    wallHeight,
                    z + 2.0f,
                    tunnelWidth,
                    wallHeight,
                    z,
                    -1.0f,
                    0.0f,
                    0.0f);
        }

        // Store geometry by type for proper texture rendering
        this->wallVertices = std::move(wallVertices);
        this->floorVertices = std::move(floorVertices);
        this->ceilingVertices = std::move(ceilingVertices);

        return {};
    }

    void MazeBackground::addWallQuad(Vector<float>& vertices, float x, float z, float size, float height)
    {
        // Add 4 wall faces for this cell
        float half = size * 0.5f;

        // North wall (positive Z)
        addQuad(vertices,
                x - half,
                0.0f,
                z + half,
                x + half,
                0.0f,
                z + half,
                x + half,
                height,
                z + half,
                x - half,
                height,
                z + half,
                0.0f,
                0.0f,
                -1.0f);

        // South wall (negative Z)
        addQuad(vertices,
                x + half,
                0.0f,
                z - half,
                x - half,
                0.0f,
                z - half,
                x - half,
                height,
                z - half,
                x + half,
                height,
                z - half,
                0.0f,
                0.0f,
                1.0f);

        // East wall (positive X)
        addQuad(vertices,
                x + half,
                0.0f,
                z - half,
                x + half,
                0.0f,
                z + half,
                x + half,
                height,
                z + half,
                x + half,
                height,
                z - half,
                -1.0f,
                0.0f,
                0.0f);

        // West wall (negative X)
        addQuad(vertices,
                x - half,
                0.0f,
                z + half,
                x - half,
                0.0f,
                z - half,
                x - half,
                height,
                z - half,
                x - half,
                height,
                z + half,
                1.0f,
                0.0f,
                0.0f);
    }

    void MazeBackground::addFloorQuad(Vector<float>& vertices, float x, float z, float size)
    {
        float half = size * 0.5f;
        addQuad(vertices,
                x - half,
                0.0f,
                z - half,
                x + half,
                0.0f,
                z - half,
                x + half,
                0.0f,
                z + half,
                x - half,
                0.0f,
                z + half,
                0.0f,
                1.0f,
                0.0f);
    }

    void MazeBackground::addCeilingQuad(Vector<float>& vertices, float x, float z, float size, float height)
    {
        float half = size * 0.5f;
        addQuad(vertices,
                x - half,
                height,
                z + half,
                x + half,
                height,
                z + half,
                x + half,
                height,
                z - half,
                x - half,
                height,
                z - half,
                0.0f,
                -1.0f,
                0.0f);
    }

    void MazeBackground::addQuad(
        Vector<float>& vertices,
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
        float nz)
    {
        // Triangle 1
        vertices.insert(vertices.end(), {x1, y1, z1, 0.0f, 0.0f, nx, ny, nz});
        vertices.insert(vertices.end(), {x2, y2, z2, 1.0f, 0.0f, nx, ny, nz});
        vertices.insert(vertices.end(), {x3, y3, z3, 1.0f, 1.0f, nx, ny, nz});

        // Triangle 2
        vertices.insert(vertices.end(), {x1, y1, z1, 0.0f, 0.0f, nx, ny, nz});
        vertices.insert(vertices.end(), {x3, y3, z3, 1.0f, 1.0f, nx, ny, nz});
        vertices.insert(vertices.end(), {x4, y4, z4, 0.0f, 1.0f, nx, ny, nz});
    }

    void MazeBackground::renderMazeGeometry()
    {
        // Helper function to render a geometry batch
        auto renderBatch = [&](Vector<float> const& vertices, CachedImage const* texture)
        {
            if (vertices.isEmpty())
                return;

            // Bind appropriate texture
            if (texture && texture->isLoaded)
            {
                glBindTexture(GL_TEXTURE_2D, texture->textureId);
            }
            else
            {
                glBindTexture(GL_TEXTURE_2D, 0);
            }

            // Upload geometry to VBO
            glBufferData(GL_ARRAY_BUFFER, vertices.getCount() * sizeof(float), vertices.asPointer(), GL_DYNAMIC_DRAW);

            // Draw
            glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(vertices.getCount() / 8));
        };

        // Render each surface type with its specific texture
        renderBatch(wallVertices, wallTexture);
        renderBatch(floorVertices, floorTexture);
        renderBatch(ceilingVertices, ceilingTexture);
    }

    void MazeBackground::renderToTexture()
    {
        if (glProgram == 0 || glFbo == 0)
        {
            return;
        }

        // Save OpenGL state like other effects
        GLint prevFbo;
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFbo);
        GLint viewport[4];
        glGetIntegerv(GL_VIEWPORT, viewport);

        // Render to our framebuffer
        glBindFramebuffer(GL_FRAMEBUFFER, glFbo);
        glViewport(0, 0, rtWidth, rtHeight);

        // Clear with maze background color
        glClearColor(0.1f, 0.1f, 0.15f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        glDisable(GL_DEPTH_TEST); // DISABLE for test
        glDisable(GL_CULL_FACE);  // DISABLE for test

        glUseProgram(glProgram);

        // TEST: Simple 3D quad directly in front of camera
        glBindVertexArray(glVao);
        glBindBuffer(GL_ARRAY_BUFFER, glVbo);

        // Generate maze geometry dynamically
        generateMazeGeometry();

        // Set up vertex attributes
        glEnableVertexAttribArray(0); // position
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(1); // texcoord
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(2); // normal
        glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(5 * sizeof(float)));

        // Update camera movement
        updateCamera();

        // Setup 3D matrices with moving camera
        float aspect = static_cast<float>(rtWidth) / static_cast<float>(rtHeight);
        auto projection = createPerspectiveMatrix(60.0f * (MathUtilities::DegToRad), aspect, 0.1f, 100.0f);

        // Camera looks straight down the tunnel (+Z direction)
        float radians = cameraAngle * (MathUtilities::DegToRad);
        float lookX = cameraX + std::sin(radians);
        float lookZ = cameraZ + std::cos(radians);
        auto view = createViewMatrix(cameraX, 0.5f, cameraZ, lookX, 0.5f, lookZ);

        // Set uniforms
        int projLoc = glGetUniformLocation(glProgram, "uProjection");
        int viewLoc = glGetUniformLocation(glProgram, "uView");
        int modelLoc = glGetUniformLocation(glProgram, "uModel");
        int texLoc = glGetUniformLocation(glProgram, "uTexture");
        int cameraLoc = glGetUniformLocation(glProgram, "uCameraPos");

        if (projLoc >= 0)
            glUniformMatrix4fv(projLoc, 1, GL_FALSE, projection.asPointer());
        if (viewLoc >= 0)
            glUniformMatrix4fv(viewLoc, 1, GL_FALSE, view.asPointer());
        if (cameraLoc >= 0)
            glUniform3f(cameraLoc, cameraX, 0.5f, cameraZ);
        if (texLoc >= 0)
            glUniform1i(texLoc, 0);

        // Identity model matrix
        Array<float, 16> identity = {};
        identity[0] = identity[5] = identity[10] = identity[15] = 1.0f;
        if (modelLoc >= 0)
            glUniformMatrix4fv(modelLoc, 1, GL_FALSE, identity.asPointer());

        // Render geometry with appropriate textures
        renderMazeGeometry();

        // Restore OpenGL state
        glBindVertexArray(0);
        glBindFramebuffer(GL_FRAMEBUFFER, prevFbo);
        glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
        glUseProgram(0);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
    }
}
