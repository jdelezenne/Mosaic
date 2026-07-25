#include "BoingBallBackground.hpp"
#include "AmbientVisualColorUtilities.hpp"

#include "Mosaic/Core/Color.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/MathUtilities.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/Graphics/GraphicsUtilities.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/UI/ColorConversion.hpp"
#include "Mosaic/UI/ThemeManager.hpp"

#include <algorithm>
#include <chrono>

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(BoingBallBackgroundProvider)
    namespace
    {
        constexpr char const* BallVertexShader = R"(
            #version 330 core
            layout(location = 0) in vec3 aPos;
            layout(location = 1) in vec3 aNormal;
            layout(location = 2) in vec2 aTexCoord;
            
            uniform mat4 uProjection;
            uniform mat4 uView;
            uniform mat4 uModel;
            uniform mat3 uNormalMatrix;
            
            out vec2 vTexCoord;
            out vec3 vNormal;
            out vec3 vWorldPos;
            
            void main()
            {
                vec4 worldPos = uModel * vec4(aPos, 1.0);
                vWorldPos = worldPos.xyz;
                vTexCoord = aTexCoord;
                vNormal = uNormalMatrix * aNormal;
                gl_Position = uProjection * uView * worldPos;
            }
        )";

        constexpr char const* BallFragmentShader = R"(
            #version 330 core
            in vec2 vTexCoord;
            in vec3 vNormal;
            in vec3 vWorldPos;
            
            uniform vec3 uLightPos;
            uniform vec3 uCameraPos;
            uniform vec3 uBallColor1;
            uniform vec3 uBallColor2;
            
            out vec4 FragColor;
            
            void main()
            {
                // Generate checkered pattern with customizable colors
                int checkerSize = 8;
                int u = int(floor(vTexCoord.x * float(checkerSize)));
                int v = int(floor(vTexCoord.y * float(checkerSize)));
                bool isColor1 = ((u + v) % 2) == 0;
                
                vec3 baseColor = isColor1 ? uBallColor1 : uBallColor2;
                
                // Directional lighting
                vec3 lightDir = normalize(uLightPos);
                vec3 normal = normalize(vNormal);
                float diff = max(dot(normal, lightDir), 0.0);
                
                // Specular highlights
                vec3 viewDir = normalize(uCameraPos - vWorldPos);
                vec3 reflectDir = reflect(-lightDir, normal);
                float spec = pow(max(dot(viewDir, reflectDir), 0.0), 32.0);
                
                // Combine lighting
                vec3 ambient = 0.3 * baseColor;
                vec3 diffuse = 0.6 * diff * baseColor;
                vec3 specular = 0.3 * spec * vec3(1.0);
                
                FragColor = vec4(ambient + diffuse + specular, 1.0);
            }
        )";

        constexpr char const* GridVertexShader = R"(
            #version 330 core
            layout(location = 0) in vec3 aPos;
            
            uniform mat4 uProjection;
            uniform mat4 uView;
            
            void main()
            {
                gl_Position = uProjection * uView * vec4(aPos, 1.0);
            }
        )";

        constexpr char const* GridFragmentShader = R"(
            #version 330 core
            
            uniform vec3 uGridColor;
            
            out vec4 FragColor;
            
            void main()
            {
                FragColor = vec4(uGridColor, 1.0);
            }
        )";

        constexpr char const* ShadowVertexShader = R"(
            #version 330 core
            layout(location = 0) in vec3 aPos;
            
            uniform mat4 uProjection;
            uniform mat4 uView;
            uniform mat4 uModel;
            
            void main()
            {
                gl_Position = uProjection * uView * uModel * vec4(aPos, 1.0);
            }
        )";

        constexpr char const* ShadowFragmentShader = R"(
            #version 330 core
            
            uniform float uShadowOpacity;
            
            out vec4 FragColor;
            
            void main()
            {
                FragColor = vec4(0.0, 0.0, 0.0, uShadowOpacity);
            }
        )";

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

        Array<float, 16> createModelMatrix(float x, float y, float z, float rotX, float rotY, float rotZ, float scale = 1.0f)
        {
            // Convert degrees to radians
            float rx = rotX * MathUtilities::DegToRad;
            float ry = rotY * MathUtilities::DegToRad;
            float rz = rotZ * MathUtilities::DegToRad;

            // Rotation matrices
            float cosX = std::cos(rx), sinX = std::sin(rx);
            float cosY = std::cos(ry), sinY = std::sin(ry);
            float cosZ = std::cos(rz), sinZ = std::sin(rz);

            Array<float, 16> matrix = {};

            // Combined rotation and scale
            matrix[0] = scale * (cosY * cosZ);
            matrix[1] = scale * (cosX * sinZ + sinX * sinY * cosZ);
            matrix[2] = scale * (sinX * sinZ - cosX * sinY * cosZ);
            matrix[3] = 0.0f;

            matrix[4] = scale * (-cosY * sinZ);
            matrix[5] = scale * (cosX * cosZ - sinX * sinY * sinZ);
            matrix[6] = scale * (sinX * cosZ + cosX * sinY * sinZ);
            matrix[7] = 0.0f;

            matrix[8] = scale * sinY;
            matrix[9] = scale * (-sinX * cosY);
            matrix[10] = scale * (cosX * cosY);
            matrix[11] = 0.0f;

            // Translation
            matrix[12] = x;
            matrix[13] = y;
            matrix[14] = z;
            matrix[15] = 1.0f;

            return matrix;
        }

        Array<float, 9> createNormalMatrix(Array<float, 16> const& modelMatrix)
        {
            // Extract upper-left 3x3 matrix and compute inverse transpose
            Array<float, 9> normalMatrix = {};

            // Simple case: if model matrix is just rotation and uniform scale
            normalMatrix[0] = modelMatrix[0];
            normalMatrix[1] = modelMatrix[1];
            normalMatrix[2] = modelMatrix[2];
            normalMatrix[3] = modelMatrix[4];
            normalMatrix[4] = modelMatrix[5];
            normalMatrix[5] = modelMatrix[6];
            normalMatrix[6] = modelMatrix[8];
            normalMatrix[7] = modelMatrix[9];
            normalMatrix[8] = modelMatrix[10];

            return normalMatrix;
        }

        GLuint createShaderProgram(String const& vertexSource, String const& fragmentSource)
        {
            return Graphics::ShaderUtilities::createProgram(vertexSource, fragmentSource);
        }
    }

    bool BoingBallBackground::initialize()
    {
        auto now = std::chrono::high_resolution_clock::now();
        lastUpdateTime = std::chrono::duration<double>(now.time_since_epoch()).count();
        return true;
    }

    void BoingBallBackground::finalize()
    {
        if (glTextureId != 0)
        {
            GLuint id = glTextureId;
            glDeleteTextures(1, &id);
            glTextureId = 0;
        }

        if (glDepthBuffer != 0)
        {
            GLuint id = glDepthBuffer;
            glDeleteRenderbuffers(1, &id);
            glDepthBuffer = 0;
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

        if (gridProgram != 0)
        {
            glDeleteProgram(gridProgram);
            gridProgram = 0;
        }

        if (shadowProgram != 0)
        {
            glDeleteProgram(shadowProgram);
            shadowProgram = 0;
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

        if (glEbo != 0)
        {
            GLuint id = glEbo;
            glDeleteBuffers(1, &id);
            glEbo = 0;
        }

        if (gridVao != 0)
        {
            GLuint id = gridVao;
            glDeleteVertexArrays(1, &id);
            gridVao = 0;
        }

        if (gridVbo != 0)
        {
            GLuint id = gridVbo;
            glDeleteBuffers(1, &id);
            gridVbo = 0;
        }

        if (shadowVao != 0)
        {
            GLuint id = shadowVao;
            glDeleteVertexArrays(1, &id);
            shadowVao = 0;
        }

        if (shadowVbo != 0)
        {
            GLuint id = shadowVbo;
            glDeleteBuffers(1, &id);
            shadowVbo = 0;
        }
    }

    void BoingBallBackground::update(ImVec2 const& desiredSize)
    {
        ensureResources(desiredSize);

        auto now = std::chrono::high_resolution_clock::now();
        double currentTime = std::chrono::duration<double>(now.time_since_epoch()).count();
        float deltaTime = static_cast<float>(currentTime - lastUpdateTime);
        lastUpdateTime = currentTime;

        animationTime += deltaTime;
        updateBallPhysics(deltaTime);
    }

    void BoingBallBackground::render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size)
    {
        if (glTextureId == 0 || rtWidth <= 0 || rtHeight <= 0)
        {
            return;
        }

        renderToTexture();

        // Convert OpenGL texture to ImGui image and render
        drawList->AddImage(reinterpret_cast<void*>(static_cast<intptr_t>(glTextureId)),
                           origin,
                           ImVec2(origin.x + size.x, origin.y + size.y),
                           ImVec2(0, 0), // Correct OpenGL texture coordinates
                           ImVec2(1, 1));
    }

    void BoingBallBackground::ensureResources(ImVec2 const& desiredSize)
    {
        int targetWidth = static_cast<int>(desiredSize.x);
        int targetHeight = static_cast<int>(desiredSize.y);

        if (targetWidth <= 0 || targetHeight <= 0)
        {
            return;
        }

        bool needsResize = (targetWidth != rtWidth) || (targetHeight != rtHeight);

        if (needsResize)
        {
            rtWidth = targetWidth;
            rtHeight = targetHeight;

            // Recreate framebuffer
            if (glFbo != 0)
            {
                GLuint id = glFbo;
                glDeleteFramebuffers(1, &id);
                glFbo = 0;
            }

            if (glTextureId != 0)
            {
                GLuint id = glTextureId;
                glDeleteTextures(1, &id);
                glTextureId = 0;
            }

            if (glDepthBuffer != 0)
            {
                GLuint id = glDepthBuffer;
                glDeleteRenderbuffers(1, &id);
                glDepthBuffer = 0;
            }
        }

        // Create framebuffer if needed
        if (glFbo == 0)
        {
            glGenFramebuffers(1, &glFbo);
            glBindFramebuffer(GL_FRAMEBUFFER, glFbo);

            // Color texture
            glGenTextures(1, &glTextureId);
            glBindTexture(GL_TEXTURE_2D, glTextureId);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, rtWidth, rtHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, glTextureId, 0);

            // Depth buffer
            glGenRenderbuffers(1, &glDepthBuffer);
            glBindRenderbuffer(GL_RENDERBUFFER, glDepthBuffer);
            glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, rtWidth, rtHeight);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, glDepthBuffer);

            if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            {
                MOSAIC_LOG_ERROR("BoingBall", "Framebuffer not complete!");
            }

            glBindFramebuffer(GL_FRAMEBUFFER, 0);
        }

        // Create shaders if needed
        if (glProgram == 0)
        {
            glProgram = createShaderProgram(BallVertexShader, BallFragmentShader);
            if (glProgram == 0)
            {
                MOSAIC_LOG_ERROR("BoingBall", "Failed to create ball shader program");
                return;
            }
        }

        if (gridProgram == 0)
        {
            gridProgram = createShaderProgram(GridVertexShader, GridFragmentShader);
            if (gridProgram == 0)
            {
                MOSAIC_LOG_ERROR("BoingBall", "Failed to create grid shader program");
                return;
            }
        }

        if (shadowProgram == 0)
        {
            shadowProgram = createShaderProgram(ShadowVertexShader, ShadowFragmentShader);
            if (shadowProgram == 0)
            {
                MOSAIC_LOG_ERROR("BoingBall", "Failed to create shadow shader program");
                return;
            }
        }

        // Generate geometry if needed
        if (sphereVertices.isEmpty())
        {
            generateSphere();
        }

        // Create VAOs/VBOs if needed
        if (glVao == 0)
        {
            // Sphere VAO
            glGenVertexArrays(1, &glVao);
            glGenBuffers(1, &glVbo);
            glGenBuffers(1, &glEbo);

            glBindVertexArray(glVao);
            glBindBuffer(GL_ARRAY_BUFFER, glVbo);
            glBufferData(GL_ARRAY_BUFFER, sphereVertices.getCount() * sizeof(float), sphereVertices.asPointer(), GL_STATIC_DRAW);

            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, glEbo);
            glBufferData(GL_ELEMENT_ARRAY_BUFFER, sphereIndices.getCount() * sizeof(unsigned int), sphereIndices.asPointer(), GL_STATIC_DRAW);

            // Position attribute (location 0)
            glEnableVertexAttribArray(0);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
            // Normal attribute (location 1)
            glEnableVertexAttribArray(1);
            glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float)));
            // Texture coordinate attribute (location 2)
            glEnableVertexAttribArray(2);
            glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(6 * sizeof(float)));

            // Grid VAO
            glGenVertexArrays(1, &gridVao);
            glGenBuffers(1, &gridVbo);

            // Generate grid geometry
            gridVertices.removeAll();

            for (int i = -GridSize; i <= GridSize; ++i)
            {
                float pos = i * GridSpacing;
                // Horizontal lines
                float h0[3] = {-GridSize * GridSpacing, 0.0f, pos};
                float h1[3] = {GridSize * GridSpacing, 0.0f, pos};
                gridVertices.append(Ark::Collections::Slice<float>(h0, 3));
                gridVertices.append(Ark::Collections::Slice<float>(h1, 3));
                // Vertical lines
                float v0[3] = {pos, 0.0f, -GridSize * GridSpacing};
                float v1[3] = {pos, 0.0f, GridSize * GridSpacing};
                gridVertices.append(Ark::Collections::Slice<float>(v0, 3));
                gridVertices.append(Ark::Collections::Slice<float>(v1, 3));
            }
            gridVertexCount = gridVertices.getCount() / 3;

            glBindVertexArray(gridVao);
            glBindBuffer(GL_ARRAY_BUFFER, gridVbo);
            glBufferData(GL_ARRAY_BUFFER, gridVertices.getCount() * sizeof(float), gridVertices.asPointer(), GL_STATIC_DRAW);
            glEnableVertexAttribArray(0);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);

            // Shadow VAO (circular shadow)
            glGenVertexArrays(1, &shadowVao);
            glGenBuffers(1, &shadowVbo);

            // Generate circular shadow geometry
            Vector<float> shadowVertices;
            const int circleSegments = 20;
            const float shadowRadius = BallRadius * 0.8f; // Slightly smaller than ball

            // Center vertex
            {
                float c[3] = {0.0f, 0.01f, 0.0f};
                shadowVertices.append(Ark::Collections::Slice<float>(c, 3));
            }

            // Circle vertices
            for (int i = 0; i <= circleSegments; ++i)
            {
                float angle = Mosaic::MathUtilities::Tau * static_cast<float>(i) / static_cast<float>(circleSegments);
                float x = shadowRadius * std::cos(angle);
                float z = shadowRadius * std::sin(angle);
                float p[3] = {x, 0.01f, z};
                shadowVertices.append(Ark::Collections::Slice<float>(p, 3));
            }

            glBindVertexArray(shadowVao);
            glBindBuffer(GL_ARRAY_BUFFER, shadowVbo);
            glBufferData(GL_ARRAY_BUFFER, shadowVertices.getCount() * sizeof(float), shadowVertices.asPointer(), GL_STATIC_DRAW);
            glEnableVertexAttribArray(0);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);

            glBindVertexArray(0);
        }
    }

    void BoingBallBackground::generateSphere()
    {
        sphereVertices.removeAll();
        sphereIndices.removeAll();

        constexpr float Pi = Mosaic::MathUtilities::Pi;
        constexpr float TwoPi = Mosaic::MathUtilities::Tau;

        // Generate sphere vertices using standard UV sphere algorithm
        for (int stack = 0; stack <= SphereStacks; ++stack)
        {
            float stackAngle = Mosaic::MathUtilities::Pi * static_cast<float>(stack) / static_cast<float>(SphereStacks);
            float sinStack = std::sin(stackAngle);
            float cosStack = std::cos(stackAngle);

            for (int slice = 0; slice <= SphereSlices; ++slice)
            {
                float sliceAngle = Mosaic::MathUtilities::Tau * static_cast<float>(slice) / static_cast<float>(SphereSlices);
                float sinSlice = std::sin(sliceAngle);
                float cosSlice = std::cos(sliceAngle);

                // Calculate position
                float x = BallRadius * sinStack * cosSlice;
                float y = BallRadius * cosStack;
                float z = BallRadius * sinStack * sinSlice;

                // Position
                sphereVertices.append(x);
                sphereVertices.append(y);
                sphereVertices.append(z);

                // Normal (normalized position for unit sphere)
                float length = std::sqrt(x * x + y * y + z * z);
                sphereVertices.append(x / length);
                sphereVertices.append(y / length);
                sphereVertices.append(z / length);

                // Texture coordinates (UV mapping)
                float u = static_cast<float>(slice) / static_cast<float>(SphereSlices);
                float v = static_cast<float>(stack) / static_cast<float>(SphereStacks);
                sphereVertices.append(u);
                sphereVertices.append(v);
            }
        }

        // Generate sphere indices (two triangles per quad)
        for (int stack = 0; stack < SphereStacks; ++stack)
        {
            for (int slice = 0; slice < SphereSlices; ++slice)
            {
                unsigned int first = static_cast<unsigned int>(stack * (SphereSlices + 1) + slice);
                unsigned int second = static_cast<unsigned int>(first + SphereSlices + 1);

                // First triangle
                sphereIndices.append(first);
                sphereIndices.append(second);
                sphereIndices.append(first + 1);

                // Second triangle
                sphereIndices.append(second);
                sphereIndices.append(second + 1);
                sphereIndices.append(first + 1);
            }
        }

        sphereIndexCount = sphereIndices.getCount();
        MOSAIC_LOG_DEBUG("BoingBall", "Generated sphere with {} vertices and {} triangles", sphereVertices.getCount() / 8, sphereIndexCount / 3);
    }

    void BoingBallBackground::updateBallPhysics(float deltaTime)
    {
        // Update position based on velocity
        ballX += velocityX * deltaTime;
        ballY += velocityY * deltaTime;
        ballZ += velocityZ * deltaTime;

        // Apply gravity
        velocityY += Gravity * deltaTime;

        // Check for floor collision
        if (ballY - BallRadius <= FloorY)
        {
            ballY = FloorY + BallRadius;
            velocityY = -velocityY * BounceRestitution;

            // Add energy restoration to prevent tiny bounces
            if (std::abs(velocityY) < 1.0f)
            {
                velocityY = velocityY < 0 ? -2.0f : 2.0f;
            }
        }

        // Check for boundary collisions
        if (ballX - BallRadius <= -BoundaryX || ballX + BallRadius >= BoundaryX)
        {
            ballX = std::clamp(ballX, -BoundaryX + BallRadius, BoundaryX - BallRadius);
            velocityX = -velocityX * BounceRestitution;
        }

        if (ballZ - BallRadius <= -BoundaryZ || ballZ + BallRadius >= BoundaryZ)
        {
            ballZ = std::clamp(ballZ, -BoundaryZ + BallRadius, BoundaryZ - BallRadius);
            velocityZ = -velocityZ * BounceRestitution;
        }

        // Update rotation based on movement
        ballRotationX += rotationSpeedX * deltaTime;
        ballRotationY += rotationSpeedY * deltaTime;
        ballRotationZ += rotationSpeedZ * deltaTime;

        // Keep rotations in reasonable range
        while (ballRotationX > 360.0f)
            ballRotationX -= 360.0f;
        while (ballRotationY > 360.0f)
            ballRotationY -= 360.0f;
        while (ballRotationZ > 360.0f)
            ballRotationZ -= 360.0f;
    }

    void BoingBallBackground::renderToTexture()
    {
        if (glProgram == 0 || glFbo == 0)
        {
            return;
        }

        // Save OpenGL state
        GLint prevFbo;
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFbo);
        GLint viewport[4];
        glGetIntegerv(GL_VIEWPORT, viewport);
        GLboolean depthTestEnabled = glIsEnabled(GL_DEPTH_TEST);
        GLboolean blendEnabled = glIsEnabled(GL_BLEND);

        // Render to our framebuffer
        glBindFramebuffer(GL_FRAMEBUFFER, glFbo);
        glViewport(0, 0, rtWidth, rtHeight);

        // Check if we're in foreground mode
        bool isForegroundMode = false;
        if (auto* visualService = tryGetService<AmbientVisualService>())
        {
            isForegroundMode = visualService->isForegroundMode();
        }

        // Clear with appropriate background
        if (isForegroundMode)
        {
            glClearColor(0.0f, 0.0f, 0.0f, 0.0f); // Transparent background for foreground mode
        }
        else
        {
            glClearColor(0.05f, 0.05f, 0.15f, 1.0f); // Dark blue background for background mode
        }
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glEnable(GL_DEPTH_TEST);

        // Setup camera
        float aspect = static_cast<float>(rtWidth) / static_cast<float>(rtHeight);
        auto projection = createPerspectiveMatrix(60.0f * MathUtilities::DegToRad, aspect, 0.1f, 100.0f);

        // Camera position looking down at angle like original Amiga demo
        float cameraX = 0.0f;
        float cameraY = 5.0f; // Lower camera for better ball view
        float cameraZ = 5.0f; // Closer to the action
        auto view = createViewMatrix(cameraX, cameraY, cameraZ, 0.0f, 2.5f, 0.0f);

        // Render grid
        renderGrid();

        // Render shadow
        renderShadow();

        // Render ball
        renderBall();

        // Store foreground mode state for other render methods
        static bool lastForegroundMode = isForegroundMode;
        lastForegroundMode = isForegroundMode;

        // Restore OpenGL state
        glBindFramebuffer(GL_FRAMEBUFFER, prevFbo);
        glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);

        if (!depthTestEnabled)
            glDisable(GL_DEPTH_TEST);
        if (blendEnabled)
            glEnable(GL_BLEND);
    }

    void BoingBallBackground::renderGrid()
    {
        // Check if grid should be visible
        bool showGrid = ExtensionSettings::get<bool>("boingball.showGrid");

        if (!showGrid || gridProgram == 0 || gridVao == 0)
            return;

        glUseProgram(gridProgram);

        float aspect = static_cast<float>(rtWidth) / static_cast<float>(rtHeight);
        auto projection = createPerspectiveMatrix(60.0f * MathUtilities::DegToRad, aspect, 0.1f, 100.0f);
        auto view = createViewMatrix(0.0f, 5.0f, 5.0f, 0.0f, 2.5f, 0.0f);

        glUniformMatrix4fv(glGetUniformLocation(gridProgram, "uProjection"), 1, GL_FALSE, projection.asPointer());
        glUniformMatrix4fv(glGetUniformLocation(gridProgram, "uView"), 1, GL_FALSE, view.asPointer());

        // Get grid color from theme/settings using centralized AccentColorUtilities
        ImVec4 gridColor = Theme::Accent();
        ImGuiStorage* storage = ImGui::GetStateStorage();
        ImGuiID key = ImGui::getID("__mosaic_aurora_color_mode");
        int modeInt = storage->GetInt(key, 0); // 0: accent; 2+ fixed palette
        gridColor = UI::AmbientVisual::EffectColorUtilities::getAccentColorForMode(modeInt, gridColor);

        glUniform3f(glGetUniformLocation(gridProgram, "uGridColor"), gridColor.x, gridColor.y, gridColor.z);

        glBindVertexArray(gridVao);
        glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(gridVertexCount));
    }

    void BoingBallBackground::renderShadow()
    {
        if (shadowProgram == 0 || shadowVao == 0)
            return;

        // Check foreground mode for shadow opacity
        bool isForegroundMode = false;
        if (auto* visualService = tryGetService<AmbientVisualService>())
        {
            isForegroundMode = visualService->isForegroundMode();
        }

        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        glUseProgram(shadowProgram);

        float aspect = static_cast<float>(rtWidth) / static_cast<float>(rtHeight);
        auto projection = createPerspectiveMatrix(60.0f * MathUtilities::DegToRad, aspect, 0.1f, 100.0f);
        auto view = createViewMatrix(0.0f, 5.0f, 5.0f, 0.0f, 2.5f, 0.0f);

        // Shadow follows ball position on ground
        auto model = createModelMatrix(ballX, 0.0f, ballZ, 0.0f, 0.0f, 0.0f, 1.0f);

        glUniformMatrix4fv(glGetUniformLocation(shadowProgram, "uProjection"), 1, GL_FALSE, projection.asPointer());
        glUniformMatrix4fv(glGetUniformLocation(shadowProgram, "uView"), 1, GL_FALSE, view.asPointer());
        glUniformMatrix4fv(glGetUniformLocation(shadowProgram, "uModel"), 1, GL_FALSE, model.asPointer());

        // Set shadow opacity based on render mode
        float shadowOpacity = isForegroundMode ? 0.15f : 0.3f; // More subtle in foreground
        glUniform1f(glGetUniformLocation(shadowProgram, "uShadowOpacity"), shadowOpacity);

        glBindVertexArray(shadowVao);
        glDrawArrays(GL_TRIANGLE_FAN, 0, 22); // 1 center + 21 circle vertices

        glDisable(GL_BLEND);
    }

    void BoingBallBackground::renderBall()
    {
        if (glProgram == 0 || glVao == 0)
            return;

        glUseProgram(glProgram);

        float aspect = static_cast<float>(rtWidth) / static_cast<float>(rtHeight);
        auto projection = createPerspectiveMatrix(60.0f * MathUtilities::DegToRad, aspect, 0.1f, 100.0f);
        auto view = createViewMatrix(0.0f, 5.0f, 5.0f, 0.0f, 2.5f, 0.0f);
        auto model = createModelMatrix(ballX, ballY, ballZ, ballRotationX, ballRotationY, ballRotationZ, 1.0f);
        auto normalMatrix = createNormalMatrix(model);

        glUniformMatrix4fv(glGetUniformLocation(glProgram, "uProjection"), 1, GL_FALSE, projection.asPointer());
        glUniformMatrix4fv(glGetUniformLocation(glProgram, "uView"), 1, GL_FALSE, view.asPointer());
        glUniformMatrix4fv(glGetUniformLocation(glProgram, "uModel"), 1, GL_FALSE, model.asPointer());
        glUniformMatrix3fv(glGetUniformLocation(glProgram, "uNormalMatrix"), 1, GL_FALSE, normalMatrix.asPointer());

        // Lighting
        glUniform3f(glGetUniformLocation(glProgram, "uLightPos"), 2.0f, 5.0f, 3.0f);
        glUniform3f(glGetUniformLocation(glProgram, "uCameraPos"), 0.0f, 5.0f, 5.0f);

        ImVec4 ballColor1 = UI::toImVec4(ExtensionSettings::get<Color>("boingball.color1"));
        ImVec4 ballColor2 = UI::toImVec4(ExtensionSettings::get<Color>("boingball.color2"));

        glUniform3f(glGetUniformLocation(glProgram, "uBallColor1"), ballColor1.x, ballColor1.y, ballColor1.z);
        glUniform3f(glGetUniformLocation(glProgram, "uBallColor2"), ballColor2.x, ballColor2.y, ballColor2.z);

        glBindVertexArray(glVao);
        glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(sphereIndexCount), GL_UNSIGNED_INT, 0);
    }
}
