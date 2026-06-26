#include "EarthView.hpp"

#include "Mosaic/Core/Assert.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/MathUtilities.hpp"
#include "Mosaic/Extensions/ExtensionService.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/Graphics/GraphicsUtilities.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

#include "Mosaic/Core/SortedMap.hpp"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <nlohmann/json.hpp>

namespace Mosaic
{
    EarthView::EarthView()
        : ToolView(UI::ViewLayoutFlags::None)
    {
    }

    bool EarthView::initialize()
    {
        MOSAIC_LOG_DEBUG("EarthView", "Initializing Earth Sphere view");

        // Initialize ImageCache with SystemService
        if (auto* systemService = MOSAIC_SERVICE(SystemService))
        {
            imageCache = std::make_unique<ImageCache>(systemService);
        }
        else
        {
            MOSAIC_LOG_WARNING("EarthView", "SystemService not available, ImageCache not initialized");
        }

        loadSettings();
        generateSphere();

        // HTTP client defaults for Nominatim
        httpClient.setDefaultHeader("User-Agent", "Mosaic.Earth/1.0 (contact@example.com)");
        httpClient.setDefaultTimeout(10);

        // Initialize camera modes to reasonable defaults
        orbitTarget = {0.0f, 0.0f, 0.0f};
        // Initialize from settings once; do not override on every frame
        orbitDistance = ExtensionSettings::get<float>("cameraDistance");
        flyPosition = {0.0f, 0.0f, 3.0f};
        panTruckPosition = {0.0f, 0.0f, 3.0f};
        panTruckTarget = {0.0f, 0.0f, 0.0f};

        return true;
    }

    void EarthView::finalize()
    {
        MOSAIC_LOG_DEBUG("EarthView", "Finalizing Sphere view");
        destroyGL();
    }

    void EarthView::renderContent()
    {
        loadSettings();

        // Render camera mode toolbar
        renderCameraToolbar();
        ImGui::sameLine();
        renderCitySearch();

        ImVec2 const canvasSize = ImGui::getContentSize();

        if (canvasSize.x <= 0 || canvasSize.y <= 0)
        {
            return;
        }

        ensureGL();

        if (!glReady)
        {
            ImGui::text("Failed to initialize OpenGL resources");
            return;
        }

        // Render simple sphere
        renderSphere(canvasSize);
    }

    void EarthView::ensureGL()
    {
        if (glReady)
        {
            return;
        }

        if (!createShaders())
        {
            MOSAIC_LOG_ERROR("EarthView", "Failed to create shaders");
            return;
        }

        if (!createSkyboxShaders())
        {
            MOSAIC_LOG_ERROR("EarthView", "Failed to create skybox shaders");
            return;
        }

        if (!loadTextures())
        {
            MOSAIC_LOG_ERROR("EarthView", "Failed to load textures");
            return;
        }

        setupBuffers();
        setupSkyboxBuffers();
        createMarkerShaders();
        createMarker3DShaders();
        setupMarkerBuffers();
        setupMarkerSphere();
        glReady = true;

        MOSAIC_LOG_DEBUG("EarthView", "OpenGL resources initialized successfully");
    }

    void EarthView::destroyGL()
    {
        if (!glReady)
        {
            return;
        }

        // Clean up OpenGL resources
        if (depthBuffer != 0)
        {
            GLuint buf = depthBuffer;
            glDeleteRenderbuffers(1, &buf);
            depthBuffer = 0;
        }

        if (colorTexture != 0)
        {
            GLuint tex = colorTexture;
            glDeleteTextures(1, &tex);
            colorTexture = 0;
        }

        if (framebuffer != 0)
        {
            GLuint fb = framebuffer;
            glDeleteFramebuffers(1, &fb);
            framebuffer = 0;
        }

        if (ebo != 0)
        {
            GLuint buf = ebo;
            glDeleteBuffers(1, &buf);
            ebo = 0;
        }

        if (vbo != 0)
        {
            GLuint buf = vbo;
            glDeleteBuffers(1, &buf);
            vbo = 0;
        }

        if (vao != 0)
        {
            GLuint arr = vao;
            glDeleteVertexArrays(1, &arr);
            vao = 0;
        }

        if (shaderProgram != 0)
        {
            GLuint prog = shaderProgram;
            glDeleteProgram(prog);
            shaderProgram = 0;
        }

        glReady = false;
        MOSAIC_LOG_DEBUG("EarthView", "OpenGL resources cleaned up");
    }

    bool EarthView::createShaders()
    {
        char const* vertexShader = R"GLSL(
            #version 330 core
            
            layout(location = 0) in vec3 aPosition;
            layout(location = 1) in vec3 aNormal;
            layout(location = 2) in vec2 aTexCoord;
            
            uniform mat4 uMVP;
            
            out vec3 vNormal;
            out vec2 vTexCoord;
            
            void main()
            {
                vNormal = aNormal;
                vTexCoord = aTexCoord;
                gl_Position = uMVP * vec4(aPosition, 1.0);
            }
        )GLSL";

        char const* fragmentShader = R"GLSL(
            #version 330 core
            
            in vec3 vNormal;
            in vec2 vTexCoord;
            
            uniform sampler2D uTexture;
            
            out vec4 FragColor;
            
            void main()
            {
                // Sample earth texture with X mirrored to correct longitude orientation
                vec2 uv = vec2(1.0 - vTexCoord.x, vTexCoord.y);
                vec3 earthColor = texture(uTexture, uv).rgb;
                
                // Simple diffuse lighting with fixed light
                vec3 lightDir = normalize(vec3(0.5, 0.8, 0.3));
                vec3 normal = normalize(vNormal);
                float diffuse = max(dot(normal, lightDir), 0.3);
                
                // Apply lighting to textured surface
                vec3 result = earthColor * diffuse;
                
                FragColor = vec4(result, 1.0);
            }
        )GLSL";

        shaderProgram = Graphics::ShaderUtilities::createProgram(vertexShader, fragmentShader);
        if (shaderProgram == 0)
        {
            MOSAIC_LOG_ERROR("EarthView", "Failed to create shader program");
            return false;
        }
        MOSAIC_LOG_DEBUG("EarthView", "Shader program created successfully: {}", shaderProgram);
        return true;
    }

    bool EarthView::createSkyboxShaders()
    {
        char const* vertexShader = R"GLSL(
            #version 330 core
            layout(location = 0) in vec3 aPos;
            uniform mat4 uProj;
            uniform mat4 uViewRot;
            out vec3 vDir;
            void main(){
                vDir = (uViewRot * vec4(aPos, 0.0)).xyz;
                gl_Position = uProj * vec4(aPos, 1.0);
            }
        )GLSL";

        char const* fragmentShader = R"GLSL(
            #version 330 core
            in vec3 vDir;
            uniform sampler2D uStars;
            out vec4 FragColor;
            void main(){
                vec3 d = normalize(vDir);
                float u = atan(d.z, d.x) / (2.0*3.14159265) + 0.5;
                float v = acos(clamp(d.y, -1.0, 1.0)) / 3.14159265;
                vec3 col = texture(uStars, vec2(u, v)).rgb;
                FragColor = vec4(col, 1.0);
            }
        )GLSL";

        skyboxShaderProgram = Graphics::ShaderUtilities::createProgram(vertexShader, fragmentShader);
        return skyboxShaderProgram != 0;
    }

    bool EarthView::createMarkerShaders()
    {
        char const* vertexShader = R"GLSL(
            #version 330 core
            layout(location = 0) in vec2 aPos; // 2D quad in camera plane (-1..1)
            uniform mat4 uProj;
            uniform mat4 uView;
            uniform vec3 uMarker;
            uniform float uSize;
            uniform vec3 uRight;
            uniform vec3 uUp;
            out vec2 vUV;
            void main(){
                vUV = aPos; // use for radial glow in fragment
                vec3 offset = uRight * aPos.x * uSize + uUp * aPos.y * uSize;
                vec3 pos = uMarker + offset;
                gl_Position = uProj * uView * vec4(pos, 1.0);
            }
        )GLSL";
        char const* fragmentShader = R"GLSL(
            #version 330 core
            in vec2 vUV;
            uniform float uTime;
            out vec4 FragColor;
            void main(){
                float r = length(vUV);
                float pulse = 0.6 + 0.4 * sin(uTime * 4.0);
                float glow = smoothstep(1.0, 0.0, r) * pulse;
                vec3 color = vec3(1.0, 0.2, 0.2);
                FragColor = vec4(color, glow);
            }
        )GLSL";
        markerShaderProgram = Graphics::ShaderUtilities::createProgram(vertexShader, fragmentShader);
        return markerShaderProgram != 0;
    }

    bool EarthView::createMarker3DShaders()
    {
        char const* vs = R"GLSL(
            #version 330 core
            layout(location = 0) in vec3 aPos;
            uniform mat4 uProj;
            uniform mat4 uView;
            uniform vec3 uMarker;
            uniform float uSize;
            out vec3 vNormal;
            void main(){
                vec3 pos = uMarker + aPos * uSize;
                vNormal = normalize(aPos);
                gl_Position = uProj * uView * vec4(pos, 1.0);
            }
        )GLSL";
        char const* fs = R"GLSL(
            #version 330 core
            in vec3 vNormal;
            uniform float uTime;
            out vec4 FragColor;
            void main(){
                float pulse = 0.5 + 0.5 * sin(uTime * 4.0);
                float glow = 0.3 + 0.7 * pulse;
                vec3 color = vec3(1.0, 0.2, 0.2) * glow;
                float alpha = 0.6 * glow + 0.2;
                FragColor = vec4(color, alpha);
            }
        )GLSL";
        marker3DShaderProgram = Graphics::ShaderUtilities::createProgram(vs, fs);
        return marker3DShaderProgram != 0;
    }

    void EarthView::setupBuffers()
    {
        MOSAIC_ASSERT(!vertices.isEmpty(), "EarthView", "Vertex data must be generated before setting up buffers");
        MOSAIC_ASSERT(!indices.isEmpty(), "EarthView", "Index data must be generated before setting up buffers");

        // Generate VAO
        glGenVertexArrays(1, &vao);
        glBindVertexArray(vao);

        // Generate and setup VBO
        glGenBuffers(1, &vbo);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, vertices.getCount() * sizeof(float), vertices.asPointer(), GL_STATIC_DRAW);

        // Generate and setup EBO
        glGenBuffers(1, &ebo);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.getCount() * sizeof(unsigned int), indices.asPointer(), GL_STATIC_DRAW);

        // Setup vertex attributes
        // Position (location = 0)
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), reinterpret_cast<void*>(0));

        // Normal (location = 1)
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), reinterpret_cast<void*>(3 * sizeof(float)));

        // Texture coordinates (location = 2)
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), reinterpret_cast<void*>(6 * sizeof(float)));

        glBindVertexArray(0);
        indexCount = indices.getCount();
    }

    void EarthView::setupMarkerBuffers()
    {
        if (markerVao != 0)
            return;
        // 2D triangle in screen-aligned plane (x,y)
        float tri[] = {
            0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f};
        glGenVertexArrays(1, &markerVao);
        glBindVertexArray(markerVao);
        glGenBuffers(1, &markerVbo);
        glBindBuffer(GL_ARRAY_BUFFER, markerVbo);
        glBufferData(GL_ARRAY_BUFFER, sizeof(tri), tri, GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
        glBindVertexArray(0);
    }

    void EarthView::setupMarkerSphere()
    {
        if (markerSphereVao != 0)
            return;
        // Generate a low-poly sphere (icosphere-like lat/lon) for the marker
        const int stacks = 8;
        const int slices = 16;
        Vector<float> verts;
        Vector<unsigned int> inds;
        for (int i = 0; i <= stacks; ++i)
        {
            float v = (float)i / (float)stacks;
            float phi = v * Mosaic::MathUtilities::Pi; // 0..pi
            float y = std::cos(phi);
            float r = std::sin(phi);

            for (int j = 0; j <= slices; ++j)
            {
                float u = (float)j / (float)slices;
                float theta = u * Mosaic::MathUtilities::Tau; // 0..2pi
                float x = r * std::cos(theta);
                float z = r * std::sin(theta);
                verts.append(x);
                verts.append(y);
                verts.append(z);
            }
        }
        for (int i = 0; i < stacks; ++i)
        {
            for (int j = 0; j < slices; ++j)
            {
                unsigned int a = i * (slices + 1) + j;
                unsigned int b = a + slices + 1;
                inds.append(a);
                inds.append(b);
                inds.append(a + 1);
                inds.append(b);
                inds.append(b + 1);
                inds.append(a + 1);
            }
        }
        markerSphereIndexCount = inds.getCount();
        glGenVertexArrays(1, &markerSphereVao);
        glBindVertexArray(markerSphereVao);
        glGenBuffers(1, &markerSphereVbo);
        glBindBuffer(GL_ARRAY_BUFFER, markerSphereVbo);
        glBufferData(GL_ARRAY_BUFFER, verts.getCount() * sizeof(float), verts.asPointer(), GL_STATIC_DRAW);
        glGenBuffers(1, &markerSphereEbo);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, markerSphereEbo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, inds.getCount() * sizeof(unsigned int), inds.asPointer(), GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
        glBindVertexArray(0);
    }

    void EarthView::setupSkyboxBuffers()
    {
        if (skyboxVao != 0)
        {
            return;
        }

        // Full cube (36 vertices, GL_TRIANGLES), inward facing (disable culling)
        float const cubeVertices[] = {
            // Back face
            -1,
            -1,
            -1,
            1,
            1,
            -1,
            1,
            -1,
            -1,
            -1,
            -1,
            -1,
            -1,
            1,
            -1,
            1,
            1,
            -1,
            // Front face
            -1,
            -1,
            1,
            1,
            -1,
            1,
            1,
            1,
            1,
            -1,
            -1,
            1,
            1,
            1,
            1,
            -1,
            1,
            1,
            // Left face
            -1,
            -1,
            -1,
            -1,
            -1,
            1,
            -1,
            1,
            1,
            -1,
            -1,
            -1,
            -1,
            1,
            1,
            -1,
            1,
            -1,
            // Right face
            1,
            -1,
            -1,
            1,
            1,
            1,
            1,
            -1,
            1,
            1,
            -1,
            -1,
            1,
            1,
            -1,
            1,
            1,
            1,
            // Bottom face
            -1,
            -1,
            -1,
            1,
            -1,
            -1,
            1,
            -1,
            1,
            -1,
            -1,
            -1,
            1,
            -1,
            1,
            -1,
            -1,
            1,
            // Top face
            -1,
            1,
            -1,
            1,
            1,
            1,
            1,
            1,
            -1,
            -1,
            1,
            -1,
            -1,
            1,
            1,
            1,
            1,
            1};

        glGenVertexArrays(1, &skyboxVao);
        glBindVertexArray(skyboxVao);
        glGenBuffers(1, &skyboxVbo);
        glBindBuffer(GL_ARRAY_BUFFER, skyboxVbo);
        glBufferData(GL_ARRAY_BUFFER, sizeof(cubeVertices), cubeVertices, GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), reinterpret_cast<void*>(0));
        glBindVertexArray(0);
    }

    void EarthView::renderSkybox(float const* proj, float const* viewRotationOnly)
    {
        if (skyboxShaderProgram == 0 || skyboxVao == 0 || starsTexture == 0)
        {
            return;
        }
        glDepthMask(GL_FALSE);
        glUseProgram(skyboxShaderProgram);

        GLint locP = glGetUniformLocation(skyboxShaderProgram, "uProj");
        GLint locV = glGetUniformLocation(skyboxShaderProgram, "uViewRot");
        GLint locT = glGetUniformLocation(skyboxShaderProgram, "uStars");
        if (locP >= 0)
            glUniformMatrix4fv(locP, 1, GL_FALSE, proj);
        if (locV >= 0)
            glUniformMatrix4fv(locV, 1, GL_FALSE, viewRotationOnly);
        if (locT >= 0)
            glUniform1i(locT, 0);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, starsTexture);

        glBindVertexArray(skyboxVao);
        glDisable(GL_CULL_FACE);
        glDrawArrays(GL_TRIANGLES, 0, 36);
        glBindVertexArray(0);

        glUseProgram(0);
        glDepthMask(GL_TRUE);
    }

    void EarthView::generateSphere()
    {
        vertices.removeAll();
        indices.removeAll();

        // Generate sphere vertices using standard UV sphere algorithm
        for (int stack = 0; stack <= sphereStacks; ++stack)
        {
            float stackAngle = Mosaic::MathUtilities::Pi * static_cast<float>(stack) / static_cast<float>(sphereStacks);
            float sinStack = std::sin(stackAngle);
            float cosStack = std::cos(stackAngle);

            for (int slice = 0; slice <= sphereSlices; ++slice)
            {
                float sliceAngle = Mosaic::MathUtilities::Tau * static_cast<float>(slice) / static_cast<float>(sphereSlices);
                float sinSlice = std::sin(sliceAngle);
                float cosSlice = std::cos(sliceAngle);

                // Calculate position
                float x = sphereRadius * sinStack * cosSlice;
                float y = sphereRadius * cosStack;
                float z = sphereRadius * sinStack * sinSlice;

                // Position
                vertices.append(x);
                vertices.append(y);
                vertices.append(z);

                // Normal (normalized position for unit sphere)
                float length = std::sqrt(x * x + y * y + z * z);
                vertices.append(x / length);
                vertices.append(y / length);
                vertices.append(z / length);

                // Texture coordinates (UV mapping)
                float u = static_cast<float>(slice) / static_cast<float>(sphereSlices);
                float v = static_cast<float>(stack) / static_cast<float>(sphereStacks);
                vertices.append(u);
                vertices.append(v);
            }
        }

        // Generate sphere indices (two triangles per quad)
        for (int stack = 0; stack < sphereStacks; ++stack)
        {
            for (int slice = 0; slice < sphereSlices; ++slice)
            {
                unsigned int first = static_cast<unsigned int>(stack * (sphereSlices + 1) + slice);
                unsigned int second = static_cast<unsigned int>(first + sphereSlices + 1);

                // First triangle
                indices.append(first);
                indices.append(second);
                indices.append(first + 1);

                // Second triangle
                indices.append(second);
                indices.append(second + 1);
                indices.append(first + 1);
            }
        }

        MOSAIC_LOG_INFO("EarthView", "Generated sphere with {} vertices and {} triangles", vertices.getCount() / 8, indices.getCount() / 3);
        MOSAIC_LOG_DEBUG("EarthView", "First vertex: ({}, {}, {})", vertices[0], vertices[1], vertices[2]);
    }

    bool EarthView::loadTextures()
    {
        if (imageCache == nullptr)
        {
            MOSAIC_LOG_ERROR("EarthView", "ImageCache not available for texture loading");
            return false;
        }

        // Load Earth texture
        earthTexture = loadTextureFromImage("Images/earth.png");
        if (earthTexture == 0)
        {
            MOSAIC_LOG_ERROR("EarthView", "Failed to load earth.png texture");
            return false;
        }

        // Load stars texture for skybox
        starsTexture = loadTextureFromImage("Images/stars.png");
        if (starsTexture == 0)
        {
            MOSAIC_LOG_ERROR("EarthView", "Failed to load stars.png texture");
            return false;
        }

        MOSAIC_LOG_INFO("EarthView", "Successfully loaded Earth texture: {}", earthTexture);
        return true;
    }

    GLuint EarthView::loadTextureFromImage(String const& imagePath)
    {
        auto* extensionService = MOSAIC_SERVICE(ExtensionService);
        if (extensionService == nullptr)
        {
            MOSAIC_LOG_ERROR("EarthView", "ExtensionService not available for texture loading");
            return 0;
        }

        String const extensionPath = extensionService->getExtensionPath("Mosaic.Tool.Earth");
        if (extensionPath.isEmpty())
        {
            MOSAIC_LOG_ERROR("EarthView", "Could not determine extension path for texture loading");
            return 0;
        }

        std::filesystem::path const fullPath = std::filesystem::path(extensionPath.asPointer()) / imagePath.asPointer();

        MOSAIC_LOG_DEBUG("EarthView", "Loading texture from: {}", fullPath.string());

        // Use ImageCache to get cached image
        CachedImage const* cachedImage = imageCache->getImage(fullPath.string());
        if (cachedImage == nullptr || cachedImage->textureId == 0)
        {
            MOSAIC_LOG_ERROR("EarthView", "Failed to load texture from: {}", fullPath.string());
            return 0;
        }

        MOSAIC_LOG_DEBUG("EarthView", "Cached image loaded: {}x{}, textureId: {}", cachedImage->width, cachedImage->height, cachedImage->textureId);

        return cachedImage->textureId;
    }

    void EarthView::renderSphere(ImVec2 const& canvasSize)
    {
        if (canvasSize.x <= 0 || canvasSize.y <= 0)
        {
            return;
        }

        // Get current cursor position like SceneView does
        ImVec2 origin = ImGui::GetCursorScreenPos();
        ImVec2 avail = canvasSize;

        // Ensure framebuffer is the right size
        ensureFramebuffer(static_cast<int>(avail.x), static_cast<int>(avail.y));

        // Render to framebuffer
        glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
        glViewport(0, 0, framebufferWidth, framebufferHeight);

        // Enable depth testing
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LESS);

        // Clear with space background
        glClearColor(0.05f, 0.05f, 0.1f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // Test: just clear and see if we get red background instead of black
        if (indexCount == 0)
        {
            MOSAIC_LOG_WARNING("EarthView", "No sphere geometry to render!");
        }

        // Precompute projection for skybox and scene
        // EXACT SceneView perspective setup (column-major)
        float aspect = avail.x / avail.y;
        float fovY = Mosaic::MathUtilities::degreesToRadians(45.0f);
        float zn = 0.01f, zf = 100.0f;
        float fct = 1.0f / std::tan(fovY * 0.5f);
        Mat4 proj = {};
        proj[0] = fct / aspect;
        proj[5] = fct;
        proj[10] = (zf + zn) / (zn - zf);
        proj[11] = -1;
        proj[14] = (2 * zf * zn) / (zn - zf);

        // Render skybox first (no depth write, only rotation part of view)
        if (skyboxShaderProgram != 0 && starsTexture != 0)
        {
            glDepthMask(GL_FALSE);
            glUseProgram(skyboxShaderProgram);
            // Create rotation-only view from current orientation
            Mat4 viewRot = createIdentityMatrix();
            // Derive forward from camera
            Vec3 eye = getCurrentCameraPosition();
            Vec3 target = getCurrentCameraTarget();
            Vec3 fwd = vec3Normalize(Vec3{target.x - eye.x, target.y - eye.y, target.z - eye.z});
            Vec3 upWorld{0.0f, 1.0f, 0.0f};
            Vec3 right = vec3Normalize(vec3Cross(fwd, upWorld));
            Vec3 up = vec3Cross(right, fwd);
            viewRot[0] = right.x;
            viewRot[1] = up.x;
            viewRot[2] = -fwd.x;
            viewRot[3] = 0;
            viewRot[4] = right.y;
            viewRot[5] = up.y;
            viewRot[6] = -fwd.y;
            viewRot[7] = 0;
            viewRot[8] = right.z;
            viewRot[9] = up.z;
            viewRot[10] = -fwd.z;
            viewRot[11] = 0;
            viewRot[12] = 0;
            viewRot[13] = 0;
            viewRot[14] = 0;
            viewRot[15] = 1;

            GLint locP = glGetUniformLocation(skyboxShaderProgram, "uProj");
            GLint locV = glGetUniformLocation(skyboxShaderProgram, "uViewRot");
            glUniformMatrix4fv(locP, 1, GL_FALSE, proj.asPointer());
            glUniformMatrix4fv(locV, 1, GL_FALSE, viewRot.asPointer());
            GLint locT = glGetUniformLocation(skyboxShaderProgram, "uStars");
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, starsTexture);
            glUniform1i(locT, 0);

            glBindVertexArray(skyboxVao);
            glDisable(GL_CULL_FACE);
            glDisable(GL_DEPTH_TEST);
            glDrawArrays(GL_TRIANGLES, 0, 36);
            glBindVertexArray(0);
            glUseProgram(0);
            glDepthMask(GL_TRUE);
            glEnable(GL_DEPTH_TEST);
        }

        // Update rotation focus animation (turntable)
        updateFocusRotateAnimation();

        // Use shader program
        glUseProgram(shaderProgram);

        if (shaderProgram == 0 || vao == 0 || indexCount == 0)
        {
            MOSAIC_LOG_ERROR("EarthView", "Render failed - shader: {}, vao: {}, indices: {}", shaderProgram, vao, indexCount);
        }
        else
        {
            // Handle mouse input for orbit camera
            ImGuiIO& io = ImGui::GetIO();
            if (ImGui::isWindowHovered())
            {
                // Handle mouse input based on camera mode
                if (ImGui::isMouseClicked(ImGui::MouseButton::Left))
                {
                    isDragging = true;
                    lastMousePos = io.MousePos;
                }
                if (ImGui::isMouseClicked(ImGui::MouseButton::Middle))
                {
                    isMiddleDragging = true;
                    lastMousePos = io.MousePos;
                }
                if (ImGui::isMouseClicked(ImGui::MouseButton::Right))
                {
                    isRightDragging = true;
                    lastMousePos = io.MousePos;
                }

                // Mouse wheel handling (mode-specific)
                if (io.MouseWheel != 0.0f)
                {
                    if (currentCameraMode == CameraMode::Turntable)
                    {
                        orbitDistance -= io.MouseWheel * 0.2f;
                        orbitDistance = std::max(0.5f, std::min(10.0f, orbitDistance));
                    }
                    else if (currentCameraMode == CameraMode::Truck)
                    {
                        handleTruckInput(io, {0.0f, io.MouseWheel * 10.0f}); // Simulate vertical truck movement
                    }
                }
            }

            // Release mouse buttons
            if (ImGui::isMouseReleased(ImGui::MouseButton::Left))
                isDragging = false;
            if (ImGui::isMouseReleased(ImGui::MouseButton::Middle))
                isMiddleDragging = false;
            if (ImGui::isMouseReleased(ImGui::MouseButton::Right))
                isRightDragging = false;

            // Handle camera input based on active drags and mode
            if (isDragging || isMiddleDragging || isRightDragging)
            {
                ImVec2 mouseDelta = {io.MousePos.x - lastMousePos.x, io.MousePos.y - lastMousePos.y};

                if (isDragging) // Left mouse
                {
                    switch (currentCameraMode)
                    {
                        case CameraMode::Fly:
                            handleFlyInput(io, mouseDelta);
                            break;
                        case CameraMode::Turntable:
                            handleTurntableInput(io, mouseDelta);
                            break;
                        case CameraMode::Pan:
                            handlePanInput(io, mouseDelta);
                            break;
                        case CameraMode::Truck:
                            handleTruckInput(io, mouseDelta);
                            break;
                    }
                }

                if (isMiddleDragging) // Middle mouse always pans in all modes
                {
                    handlePanInput(io, mouseDelta);
                }

                if (isRightDragging) // Right mouse always trucks in all modes
                {
                    handleTruckInput(io, mouseDelta);
                }

                lastMousePos = io.MousePos;
            }

            // Projection already computed above

            // Get camera position and target based on current mode
            Vec3 eye = getCurrentCameraPosition();
            Vec3 target = getCurrentCameraTarget();

            float eyeX = eye.x;
            float eyeY = eye.y;
            float eyeZ = eye.z;

            // Use actual camera target
            float targetX = target.x, targetY = target.y, targetZ = target.z;

            // Forward vector (normalized)
            float fx = targetX - eyeX;
            float fy = targetY - eyeY;
            float fz = targetZ - eyeZ;
            float fl = std::sqrt(fx * fx + fy * fy + fz * fz);
            if (fl > 1e-6f)
            {
                fx /= fl;
                fy /= fl;
                fz /= fl;
            }
            else
            {
                fx = 0;
                fy = 0;
                fz = -1;
            } // Fallback

            // Build stable basis via projected world-up
            float worldUpX = 0, worldUpY = 1, worldUpZ = 0;
            float upDotF = worldUpX * fx + worldUpY * fy + worldUpZ * fz;
            float upx = worldUpX - upDotF * fx;
            float upy = worldUpY - upDotF * fy;
            float upz = worldUpZ - upDotF * fz;
            float upl = std::sqrt(upx * upx + upy * upy + upz * upz);
            if (upl < 1e-6f)
            {
                upx = 0.0f;
                upy = 0.0f;
                upz = 1.0f;
                upl = 1.0f;
            }
            upx /= upl;
            upy /= upl;
            upz /= upl;

            // right = forward × up'
            float rx = fy * upz - fz * upy;
            float ry = fz * upx - fx * upz;
            float rz = fx * upy - fy * upx;
            float rl = std::sqrt(rx * rx + ry * ry + rz * rz);
            if (rl > 1e-6f)
            {
                rx /= rl;
                ry /= rl;
                rz /= rl;
            }
            else
            {
                rx = 1.0f;
                ry = 0.0f;
                rz = 0.0f;
            }

            // up = right × forward
            float ux = ry * fz - rz * fy;
            float uy = rz * fx - rx * fz;
            float uz = rx * fy - ry * fx;

            // View matrix (column-major)
            Mat4 view = {};
            view[0] = rx;
            view[1] = ux;
            view[2] = -fx;
            view[3] = 0;
            view[4] = ry;
            view[5] = uy;
            view[6] = -fy;
            view[7] = 0;
            view[8] = rz;
            view[9] = uz;
            view[10] = -fz;
            view[11] = 0;
            view[12] = -(rx * eyeX + ry * eyeY + rz * eyeZ);
            view[13] = -(ux * eyeX + uy * eyeY + uz * eyeZ);
            view[14] = (fx * eyeX + fy * eyeY + fz * eyeZ);
            view[15] = 1;

            // Apply inertia after inputs
            if (enableInertia)
            {
                // Turntable angular velocities
                orbitYaw += orbitYawVelocity;
                orbitPitch += orbitPitchVelocity;
                orbitYawVelocity *= inertiaDamping;
                orbitPitchVelocity *= inertiaDamping;

                // Fly linear velocity
                flyPosition.x += flyVelocity.x;
                flyPosition.y += flyVelocity.y;
                flyPosition.z += flyVelocity.z;
                flyVelocity.x *= inertiaDamping;
                flyVelocity.y *= inertiaDamping;
                flyVelocity.z *= inertiaDamping;
            }

            // Column-major matrix multiplication like SceneView
            Mat4 mvp = {};

            for (int j = 0; j < 4; ++j)
            {
                for (int i = 0; i < 4; ++i)
                {
                    mvp[i + j * 4] = 0;

                    for (int k = 0; k < 4; ++k)
                    {
                        mvp[i + j * 4] += proj[i + k * 4] * view[k + j * 4];
                    }
                }
            }

            // Set MVP uniform
            GLint mvpLoc = glGetUniformLocation(shaderProgram, "uMVP");
            if (mvpLoc >= 0)
            {
                glUniformMatrix4fv(mvpLoc, 1, GL_FALSE, mvp.asPointer());
            }
            else
            {
                MOSAIC_LOG_ERROR("EarthView", "Could not find uMVP uniform in shader");
            }

            // Bind earth texture
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, earthTexture);
            GLint texLoc = glGetUniformLocation(shaderProgram, "uTexture");
            if (texLoc >= 0)
            {
                glUniform1i(texLoc, 0);
            }

            // Draw sphere
            glBindVertexArray(vao);
            glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(indexCount), GL_UNSIGNED_INT, nullptr);
            glBindVertexArray(0);

            // Render marker if available
            if (hasMarker && markerShaderProgram != 0 && markerVao != 0)
            {
                // Cull markers when behind the globe: if dot(forward, marker - eye) <= 0, skip
                Vec3 eye = getCurrentCameraPosition();
                Vec3 targetPos = getCurrentCameraTarget();
                Vec3 fwd = vec3Normalize(Vec3{targetPos.x - eye.x, targetPos.y - eye.y, targetPos.z - eye.z});
                Vec3 toMarker = Vec3{markerWorldPos.x - eye.x, markerWorldPos.y - eye.y, markerWorldPos.z - eye.z};
                if (vec3Dot(fwd, toMarker) <= 0.0f)
                {
                    // Behind camera, don't draw
                }
                else
                {
                    glUseProgram(markerShaderProgram);
                    GLint locP = glGetUniformLocation(markerShaderProgram, "uProj");
                    GLint locV = glGetUniformLocation(markerShaderProgram, "uView");
                    GLint locM = glGetUniformLocation(markerShaderProgram, "uMarker");
                    GLint locS = glGetUniformLocation(markerShaderProgram, "uSize");
                    GLint locR = glGetUniformLocation(markerShaderProgram, "uRight");
                    GLint locU = glGetUniformLocation(markerShaderProgram, "uUp");
                    GLint locT = glGetUniformLocation(markerShaderProgram, "uTime");

                    if (locP >= 0)
                        glUniformMatrix4fv(locP, 1, GL_FALSE, proj.asPointer());

                    if (locV >= 0)
                        glUniformMatrix4fv(locV, 1, GL_FALSE, view.asPointer());

                    if (locM >= 0)
                        glUniform3f(locM, markerWorldPos.x, markerWorldPos.y, markerWorldPos.z);

                    if (locS >= 0)
                        glUniform1f(locS, sphereRadius * 0.04f);

                    if (locT >= 0)
                        glUniform1f(locT, (float)ImGui::GetTime());
                    // Build billboard basis from current view
                    float fx = -view[2];
                    float fy = -view[6];
                    float fz = -view[10];
                    float rx = view[0];
                    float ry = view[4];
                    float rz = view[8];
                    float ux = view[1];
                    float uy = view[5];
                    float uz = view[9];

                    if (locR >= 0)
                        glUniform3f(locR, rx, ry, rz);

                    if (locU >= 0)
                        glUniform3f(locU, ux, uy, uz);
                    // Draw a glowing 3D sphere marker with depth
                    glUseProgram(marker3DShaderProgram);
                    GLint m3locP = glGetUniformLocation(marker3DShaderProgram, "uProj");
                    GLint m3locV = glGetUniformLocation(marker3DShaderProgram, "uView");
                    GLint m3locM = glGetUniformLocation(marker3DShaderProgram, "uMarker");
                    GLint m3locS = glGetUniformLocation(marker3DShaderProgram, "uSize");
                    GLint m3locT = glGetUniformLocation(marker3DShaderProgram, "uTime");

                    if (m3locP >= 0)
                        glUniformMatrix4fv(m3locP, 1, GL_FALSE, proj.asPointer());

                    if (m3locV >= 0)
                        glUniformMatrix4fv(m3locV, 1, GL_FALSE, view.asPointer());

                    if (m3locM >= 0)
                        glUniform3f(m3locM, markerWorldPos.x, markerWorldPos.y, markerWorldPos.z);

                    if (m3locS >= 0)
                        glUniform1f(m3locS, sphereRadius * 0.03f);

                    if (m3locT >= 0)
                        glUniform1f(m3locT, (float)ImGui::GetTime());
                    glEnable(GL_DEPTH_TEST);
                    glBindVertexArray(markerSphereVao);
                    glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(markerSphereIndexCount), GL_UNSIGNED_INT, nullptr);
                    glBindVertexArray(0);
                    glUseProgram(0);
                    // No billboard triangle anymore
                }
            }
        }

        glUseProgram(0);
        glDisable(GL_DEPTH_TEST);

        // Unbind framebuffer
        glBindFramebuffer(GL_FRAMEBUFFER, 0);

        // Display the rendered texture using SceneView pattern
        ImGui::setCursorScreenPos(origin);
        ImGui::Image((void*)(intptr_t)colorTexture, avail, ImVec2(0, 1), ImVec2(1, 0));

        // Overlay HUD with last picked location
        renderLocationHUD(origin, avail);
    }

    void EarthView::renderLocationHUD(ImVec2 const& origin, ImVec2 const& avail)
    {
        if (!hasLastPicked)
            return;
        ImGui::setCursorScreenPos(ImVec2(origin.x + 8.0f, origin.y + avail.y - 64.0f));
        ImGui::beginChild("##EarthHUD", ImVec2(360.0f, 56.0f), ImGui::ChildFlags::Borders, ImGui::WindowFlags::NoScrollbar | ImGui::WindowFlags::NoMove);
        ImGui::text(lastPickedLabel);
        ImGui::text(std::format("Lat: {:.4f}  Lon: {:.4f}", lastPickedLat, lastPickedLon).c_str());
        ImGui::endChild();
    }

    // Matrix math helper implementations
    EarthView::Mat4 EarthView::createIdentityMatrix() const
    {
        return {
            1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f};
    }

    EarthView::Mat4 EarthView::createPerspectiveMatrix(float fov, float aspect, float near, float far) const
    {
        float tanHalfFov = std::tan(fov * 0.5f);

        Mat4 result = {};
        result[0] = 1.0f / (aspect * tanHalfFov);
        result[5] = 1.0f / tanHalfFov;
        result[10] = -(far + near) / (far - near);
        result[11] = -1.0f;
        result[14] = -(2.0f * far * near) / (far - near);

        return result;
    }

    EarthView::Mat4 EarthView::createLookAtMatrix(Vec3 const& eye, Vec3 const& target, Vec3 const& up) const
    {
        // Calculate forward vector
        Vec3 forward = {
            target.x - eye.x,
            target.y - eye.y,
            target.z - eye.z};
        float forwardLength = std::sqrt(forward.x * forward.x + forward.y * forward.y + forward.z * forward.z);
        forward.x /= forwardLength;
        forward.y /= forwardLength;
        forward.z /= forwardLength;

        // Calculate right vector
        Vec3 right = {
            forward.y * up.z - forward.z * up.y,
            forward.z * up.x - forward.x * up.z,
            forward.x * up.y - forward.y * up.x};
        float rightLength = std::sqrt(right.x * right.x + right.y * right.y + right.z * right.z);
        right.x /= rightLength;
        right.y /= rightLength;
        right.z /= rightLength;

        // Calculate actual up vector
        Vec3 actualUp = {
            right.y * forward.z - right.z * forward.y,
            right.z * forward.x - right.x * forward.z,
            right.x * forward.y - right.y * forward.x};

        Mat4 result = {
            right.x, actualUp.x, -forward.x, 0.0f, right.y, actualUp.y, -forward.y, 0.0f, right.z, actualUp.z, -forward.z, 0.0f, -(right.x * eye.x + right.y * eye.y + right.z * eye.z), -(actualUp.x * eye.x + actualUp.y * eye.y + actualUp.z * eye.z), forward.x * eye.x + forward.y * eye.y + forward.z * eye.z, 1.0f};

        return result;
    }

    EarthView::Mat4 EarthView::multiplyMatrices(Mat4 const& a, Mat4 const& b) const
    {
        Mat4 result = {};

        for (int row = 0; row < 4; ++row)
        {
            for (int col = 0; col < 4; ++col)
            {
                for (int k = 0; k < 4; ++k)
                {
                    result[row * 4 + col] += a[row * 4 + k] * b[k * 4 + col];
                }
            }
        }

        return result;
    }

    Quat EarthView::quatMultiply(Quat const& a, Quat const& b) const
    {
        Quat result;
        result.x = a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y;
        result.y = a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x;
        result.z = a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w;
        result.w = a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z;
        return result;
    }

    Quat EarthView::quatFromAxisAngle(float x, float y, float z, float angle) const
    {
        float halfAngle = angle * 0.5f;
        float s = std::sin(halfAngle);
        Quat result;
        result.x = x * s;
        result.y = y * s;
        result.z = z * s;
        result.w = std::cos(halfAngle);
        return result;
    }

    void EarthView::quatToMatrix(Quat const& q, float* matrix) const
    {
        // Convert quaternion to 4x4 rotation matrix (column-major)
        float xx = q.x * q.x, yy = q.y * q.y, zz = q.z * q.z;
        float xy = q.x * q.y, xz = q.x * q.z, yz = q.y * q.z;
        float wx = q.w * q.x, wy = q.w * q.y, wz = q.w * q.z;

        matrix[0] = 1 - 2 * (yy + zz);
        matrix[1] = 2 * (xy + wz);
        matrix[2] = 2 * (xz - wy);
        matrix[3] = 0;
        matrix[4] = 2 * (xy - wz);
        matrix[5] = 1 - 2 * (xx + zz);
        matrix[6] = 2 * (yz + wx);
        matrix[7] = 0;
        matrix[8] = 2 * (xz + wy);
        matrix[9] = 2 * (yz - wx);
        matrix[10] = 1 - 2 * (xx + yy);
        matrix[11] = 0;
        matrix[12] = 0;
        matrix[13] = 0;
        matrix[14] = 0;
        matrix[15] = 1;
    }

    void EarthView::ensureFramebuffer(int width, int height)
    {
        if (framebuffer != 0 && framebufferWidth == width && framebufferHeight == height)
        {
            return; // Framebuffer is already the right size
        }

        // Clean up old framebuffer if it exists
        if (depthBuffer != 0)
        {
            glDeleteRenderbuffers(1, &depthBuffer);
            depthBuffer = 0;
        }

        if (colorTexture != 0)
        {
            glDeleteTextures(1, &colorTexture);
            colorTexture = 0;
        }

        if (framebuffer != 0)
        {
            glDeleteFramebuffers(1, &framebuffer);
            framebuffer = 0;
        }

        // Create new framebuffer
        glGenFramebuffers(1, &framebuffer);
        glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);

        // Create color texture using SceneView pattern
        glGenTextures(1, &colorTexture);
        glBindTexture(GL_TEXTURE_2D, colorTexture);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, colorTexture, 0);

        // Create depth renderbuffer using SceneView pattern
        glGenRenderbuffers(1, &depthBuffer);
        glBindRenderbuffer(GL_RENDERBUFFER, depthBuffer);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, width, height);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, depthBuffer);

        // Check framebuffer completeness
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        {
            MOSAIC_LOG_ERROR("EarthView", "Framebuffer not complete!");
        }

        glBindFramebuffer(GL_FRAMEBUFFER, 0);

        framebufferWidth = width;
        framebufferHeight = height;

        MOSAIC_LOG_DEBUG("EarthView", "Created framebuffer {}x{}", width, height);
    }

    void EarthView::loadSettings()
    {
        sphereRadius = ExtensionSettings::get<float>("sphereRadius");
        sphereStacks = ExtensionSettings::get<int>("sphereStacks");
        sphereSlices = ExtensionSettings::get<int>("sphereSlices");

        // Do not reset orbitDistance here; it's initialized once at startup

        // Inertia settings
        enableInertia = ExtensionSettings::get<bool>("enableInertia");
        inertiaDamping = ExtensionSettings::get<float>("inertiaDamping");
        inertiaStrength = ExtensionSettings::get<float>("inertiaStrength");
    }

    void EarthView::renderCameraToolbar()
    {
        // Camera mode selection toolbar
        ImGui::text("Camera:");
        ImGui::sameLine();

        const char* modeNames[] = {"Fly", "Turntable", "Pan", "Truck"};
        int currentModeIndex = static_cast<int>(currentCameraMode);

        ImGui::setNextItemWidth(120);
        if (ImGui::combo("##CameraMode", &currentModeIndex, modeNames, 4))
        {
            CameraMode oldMode = currentCameraMode;
            currentCameraMode = static_cast<CameraMode>(currentModeIndex);

            // Sync camera states to prevent jumping
            if (oldMode != currentCameraMode)
            {
                syncCameraStates();
            }
        }

        ImGui::sameLine();
        ImGui::textDisabledFormat("| LMB: {} | MMB: Pan | RMB: Truck | Wheel: Zoom", modeNames[currentModeIndex]);
    }

    void EarthView::renderCitySearch()
    {
        ImGui::pushID("EarthCitySearch");
        auto provider = [this](String const& text) -> Vector<String>
        {
            Vector<String> empty;
            String q = text;
            if (q.getCount() < 2)
                return empty;

            // Return cached labels if available
            auto it = queryToLabels.find(q);
            if (it != queryToLabels.end())
                return it->second;

            // Rate-limit: 1 req/sec
            double now = ImGui::GetTime();
            if (!pendingQuery.isEmpty() && pendingQuery == q)
            {
                // If request finished, process it
                if (pendingSearch.valid() && pendingSearch.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
                {
                    auto resp = pendingSearch.get();

                    if (resp.isSuccess())
                    {
                        try
                        {
                            auto json = nlohmann::json::parse(resp.body);
                            Vector<String> labels;
                            labelToCoords.clear();
                            for (auto const& item : json)
                            {
                                if (!item.contains("display_name") || !item.contains("lat") || !item.contains("lon"))
                                    continue;
                                // Prefer city-like places
                                if (item.contains("class") && item.contains("type"))
                                {
                                    String cls = item["class"].get<String>();
                                    String typ = item["type"].get<String>();
                                    bool isCityLike = (cls == "place" && (typ == "city" || typ == "town" || typ == "village" || typ == "municipality"));
                                    if (!isCityLike)
                                        continue;
                                }
                                String label = item["display_name"].get<String>();
                                double lat = StringUtilities::tryParseDouble(item["lat"].get<String>()).getValueOr(0.0);
                                double lon = StringUtilities::tryParseDouble(item["lon"].get<String>()).getValueOr(0.0);
                                // Build unique ID suffix to avoid ImGui ID conflicts
                                String idSuffix;
                                if (item.contains("osm_id"))
                                {
                                    try
                                    {
                                        idSuffix = StringUtilities::toString(item["osm_id"].get<long long>());
                                    }
                                    catch (...)
                                    {
                                        idSuffix = StringUtilities::toString((long long)(lat * 1e6)) + ":" + StringUtilities::toString((long long)(lon * 1e6));
                                    }
                                }
                                else
                                {
                                    idSuffix = StringUtilities::toString((long long)(lat * 1e6)) + ":" + StringUtilities::toString((long long)(lon * 1e6));
                                }
                                String uniqueLabel = label + "###" + idSuffix;
                                labels.append(uniqueLabel);
                                labelToCoords[uniqueLabel] = {lat, lon};
                            }
                            queryToLabels[q] = labels;
                            // Ensure dropdown opens when results arrive
                            citySearchBox.openDropdown();
                            return labels;
                        }
                        catch (...)
                        {
                        }
                    }
                    pendingQuery.removeAll();
                }
                return empty;
            }

            if (now - lastSearchDispatchTime < 1.0)
                return empty;

            // Dispatch new async request using base URL
            Mosaic::SortedMap<Mosaic::String, Mosaic::String> parameters;
            parameters["q"] = q;
            parameters["format"] = "jsonv2";
            parameters["limit"] = "8";
            parameters["addressdetails"] = "1";
            parameters["namedetails"] = "1";
            parameters["class"] = "place"; // prefer place results
            parameters["dedupe"] = "1";
            parameters["accept-language"] = "en";
            pendingSearch = httpClient.getAsyncRequest("/search", parameters);
            pendingQuery = q;
            lastSearchDispatchTime = now;
            return empty;
        };

        String before = selectedCity;
        citySearchBox.render("##CitySearch", selectedCity, provider, "Search city...", 240.0f);
        if (selectedCity != before)
        {
            String key = selectedCity;
            size_t sep = key.findFirst("###");
            if (sep != String::noPosition)
            {
                // Preserve unique key for lookup but display clean name
                key = key; // keep full key
                String display = selectedCity.substring(0, sep);
                selectedCity = display;
            }
            auto it = labelToCoords.find(key);
            if (it != labelToCoords.end())
            {
                double lat = it->second.first;
                double lon = it->second.second;
                // Convert lat/lon (degrees) to ECEF on unit sphere matching sphere geometry
                // Sphere generation uses: x = sin(stack)*cos(slice), z = sin(stack)*sin(slice)
                // where stack ~ (pi/2 - lat), slice ~ lon. Because we flipped the texture U in the shader,
                // we mirror longitude for the visual, so use -lon here to align the marker with the map.
                // θ = π/2 - lat (colatitude), φ = lon (radians). x=sinθ cosφ, y=cosθ, z=sinθ sinφ
                double theta = (Mosaic::MathUtilities::Pi * 0.5) - Mosaic::MathUtilities::degreesToRadians(static_cast<float>(lat));
                // Mirror X for marker by negating longitude
                double phi = -static_cast<double>(Mosaic::MathUtilities::degreesToRadians(static_cast<float>(lon))) + Mosaic::MathUtilities::Pi; // mirror and shift 180° to align with texture seam
                Vec3 target = {
                    static_cast<float>(std::sin(theta) * std::cos(phi)),
                    static_cast<float>(std::cos(theta)),
                    static_cast<float>(std::sin(theta) * std::sin(phi))};
                float eps = sphereRadius * 0.02f;
                float r = sphereRadius + eps;
                markerWorldPos = Vec3{
                    target.x * r,
                    target.y * r,
                    target.z * r};
                hasMarker = true;
                hasLastPicked = true;
                lastPickedLabel = selectedCity;
                lastPickedLat = lat;
                lastPickedLon = lon;
                if (currentCameraMode == CameraMode::Turntable)
                {
                    startFocusRotateTo(Vec3{target.x * sphereRadius, target.y * sphereRadius, target.z * sphereRadius});
                }
            }
        }
        ImGui::popID();
    }

    void EarthView::handleTurntableInput(ImGuiIO const& io, ImVec2 const& mouseDelta)
    {
        // Professional orbit camera (like Xcode Scene Kit Turntable)
        float sensitivity = 0.01f;
        if (enableInertia)
        {
            orbitYawVelocity += mouseDelta.x * sensitivity * inertiaStrength;
            orbitPitchVelocity -= mouseDelta.y * sensitivity * inertiaStrength;
        }
        else
        {
            orbitYaw += mouseDelta.x * sensitivity;   // Horizontal orbit
            orbitPitch -= mouseDelta.y * sensitivity; // Vertical orbit (inverted)
        }

        // Normalize yaw and clamp pitch to avoid pole singularities
        if (orbitYaw > Mosaic::MathUtilities::Tau)
            orbitYaw -= Mosaic::MathUtilities::Tau;
        if (orbitYaw < -Mosaic::MathUtilities::Tau)
            orbitYaw += Mosaic::MathUtilities::Tau;
        float const maxPitch = Mosaic::MathUtilities::Pi * 0.5f - 0.001f;
        orbitPitch = std::clamp(orbitPitch, -maxPitch, maxPitch);
    }

    void EarthView::handleFlyInput(ImGuiIO const& io, ImVec2 const& mouseDelta)
    {
        // FPS-style camera (like Xcode Scene Kit Fly mode)
        float mouseSensitivity = 0.005f;

        // Mouse look - rotate view direction
        Quat yawRot = quatFromAxisAngle(0, 1, 0, -mouseDelta.x * mouseSensitivity);   // Yaw (horizontal)
        Quat pitchRot = quatFromAxisAngle(1, 0, 0, -mouseDelta.y * mouseSensitivity); // Pitch (vertical)

        Quat deltaRot = quatMultiply(yawRot, pitchRot);
        flyRotation = quatMultiply(deltaRot, flyRotation);

        // Movement with yaw-horizontal strafing and Q/E vertical
        float moveSpeed = 0.05f;
        float moveRight = 0.0f;
        float moveUp = 0.0f;
        float moveForward = 0.0f;

        // Input mapping: W/S forward/back, A/D left/right, Q/E down/up
        if (ImGui::IsKeyDown(ImGuiKey_W))
            moveForward += moveSpeed;
        if (ImGui::IsKeyDown(ImGuiKey_S))
            moveForward -= moveSpeed;
        if (ImGui::IsKeyDown(ImGuiKey_A))
            moveRight -= moveSpeed;
        if (ImGui::IsKeyDown(ImGuiKey_D))
            moveRight += moveSpeed;
        if (ImGui::IsKeyDown(ImGuiKey_Q))
            moveUp -= moveSpeed;
        if (ImGui::IsKeyDown(ImGuiKey_E))
            moveUp += moveSpeed;

        if (moveRight != 0.0f || moveUp != 0.0f || moveForward != 0.0f)
        {
            // Build basis from current rotation
            float rotMatrix[16];
            quatToMatrix(flyRotation, rotMatrix);

            // Camera forward is -Z column
            Vec3 forward = Vec3{-rotMatrix[8], -rotMatrix[9], -rotMatrix[10]};
            // Project forward onto horizontal plane for stable strafing
            Vec3 forwardHoriz = Vec3{forward.x, 0.0f, forward.z};
            if (vec3Length(forwardHoriz) < 1e-6f)
                forwardHoriz = Vec3{0.0f, 0.0f, -1.0f};

            forwardHoriz = vec3Normalize(forwardHoriz);
            Vec3 worldUp = Vec3{0.0f, 1.0f, 0.0f};
            Vec3 rightHoriz = vec3Normalize(vec3Cross(forwardHoriz, worldUp));

            // Compose movement in world space
            Vec3 delta = Vec3{
                rightHoriz.x * moveRight + worldUp.x * moveUp + forwardHoriz.x * moveForward,
                rightHoriz.y * moveRight + worldUp.y * moveUp + forwardHoriz.y * moveForward,
                rightHoriz.z * moveRight + worldUp.z * moveUp + forwardHoriz.z * moveForward};
            if (enableInertia)
            {
                flyVelocity.x += delta.x * inertiaStrength;
                flyVelocity.y += delta.y * inertiaStrength;
                flyVelocity.z += delta.z * inertiaStrength;
            }
            else
            {
                flyPosition.x += delta.x;
                flyPosition.y += delta.y;
                flyPosition.z += delta.z;
            }
        }
    }

    void EarthView::handlePanInput(ImGuiIO const& io, ImVec2 const& mouseDelta)
    {
        // Pan camera in screen space (like Xcode Scene Kit)
        float sensitivity = 0.01f;

        // Get current camera state for ALL modes
        Vec3 currentPos = getCurrentCameraPosition();
        Vec3 currentTarget = getCurrentCameraTarget();

        // Calculate screen-space vectors
        Vec3 forward = vec3Normalize(Vec3{currentTarget.x - currentPos.x, currentTarget.y - currentPos.y, currentTarget.z - currentPos.z});
        Vec3 right = vec3Normalize(vec3Cross(forward, Vec3{0.0f, 1.0f, 0.0f}));
        if (vec3Length(right) < 1e-6f)
        {
            if (currentCameraMode == CameraMode::Turntable)
            {
                right = vec3Normalize(Vec3{std::cos(orbitYaw), 0.0f, -std::sin(orbitYaw)});
            }
            else
            {
                right = Vec3{1.0f, 0.0f, 0.0f};
            }
        }
        Vec3 up = vec3Cross(right, forward);

        // Move in screen space: right = +X mouse, up = +Y mouse
        Vec3 panOffset = Vec3{
            (-right.x * mouseDelta.x + up.x * mouseDelta.y) * sensitivity,
            (-right.y * mouseDelta.x + up.y * mouseDelta.y) * sensitivity,
            (-right.z * mouseDelta.x + up.z * mouseDelta.y) * sensitivity};

        // Update current mode's position (and target to maintain view)
        switch (currentCameraMode)
        {
            case CameraMode::Turntable:
                orbitTarget.x += panOffset.x;
                orbitTarget.y += panOffset.y;
                orbitTarget.z += panOffset.z;
                break;
            case CameraMode::Fly:
                flyPosition.x += panOffset.x;
                flyPosition.y += panOffset.y;
                flyPosition.z += panOffset.z;
                break;
            case CameraMode::Pan:
            case CameraMode::Truck:
                panTruckPosition.x += panOffset.x;
                panTruckPosition.y += panOffset.y;
                panTruckPosition.z += panOffset.z;
                panTruckTarget.x += panOffset.x;
                panTruckTarget.y += panOffset.y;
                panTruckTarget.z += panOffset.z;
                break;
        }
    }

    void EarthView::handleTruckInput(ImGuiIO const& io, ImVec2 const& mouseDelta)
    {
        // Truck mode: dolly in/out + left/right pan (like Xcode Scene Kit)
        float dollySpeed = 0.02f;
        float panSpeed = 0.01f;

        Vec3 currentPos = getCurrentCameraPosition();
        Vec3 currentTarget = getCurrentCameraTarget();

        Vec3 forward = vec3Normalize(Vec3{currentTarget.x - currentPos.x, currentTarget.y - currentPos.y, currentTarget.z - currentPos.z});
        Vec3 right = vec3Normalize(vec3Cross(forward, Vec3{0.0f, 1.0f, 0.0f}));
        if (vec3Length(right) < 1e-6f)
        {
            if (currentCameraMode == CameraMode::Turntable)
            {
                right = vec3Normalize(Vec3{std::cos(orbitYaw), 0.0f, -std::sin(orbitYaw)});
            }
            else
            {
                right = Vec3{1.0f, 0.0f, 0.0f};
            }
        }

        // Vertical mouse = dolly in/out
        float dollyAmount = -mouseDelta.y * dollySpeed;
        // Horizontal mouse = pan left/right
        float panAmount = mouseDelta.x * panSpeed;

        // Apply movements
        Vec3 totalMovement = Vec3{
            forward.x * dollyAmount + right.x * panAmount,
            forward.y * dollyAmount + right.y * panAmount,
            forward.z * dollyAmount + right.z * panAmount};

        panTruckPosition.x += totalMovement.x;
        panTruckPosition.y += totalMovement.y;
        panTruckPosition.z += totalMovement.z;
        panTruckTarget.x += totalMovement.x;
        panTruckTarget.y += totalMovement.y;
        panTruckTarget.z += totalMovement.z;
    }

    Vec3 EarthView::getCurrentCameraPosition() const
    {
        switch (currentCameraMode)
        {
            case CameraMode::Turntable:
            {
                // Convert orbit parameters to position
                float eyeX = orbitTarget.x + orbitDistance * std::cos(orbitPitch) * std::sin(orbitYaw);
                float eyeY = orbitTarget.y + orbitDistance * std::sin(orbitPitch);
                float eyeZ = orbitTarget.z + orbitDistance * std::cos(orbitPitch) * std::cos(orbitYaw);
                return Vec3{eyeX, eyeY, eyeZ};
            }
            case CameraMode::Fly:
            {
                return flyPosition;
            }
            case CameraMode::Pan:
            case CameraMode::Truck:
            {
                return panTruckPosition;
            }
        }
        return Vec3{0.0f, 0.0f, 3.0f}; // Fallback
    }

    Vec3 EarthView::getCurrentCameraTarget() const
    {
        switch (currentCameraMode)
        {
            case CameraMode::Turntable:
                return orbitTarget;
            case CameraMode::Fly:
            {
                // Calculate target from fly position and rotation
                float forwardMatrix[16];
                quatToMatrix(flyRotation, forwardMatrix);
                return Vec3{
                    flyPosition.x - forwardMatrix[8], // Forward is -Z column
                    flyPosition.y - forwardMatrix[9],
                    flyPosition.z - forwardMatrix[10]};
            }
            case CameraMode::Pan:
            case CameraMode::Truck:
                return panTruckTarget;
        }
        return Vec3{0.0f, 0.0f, 0.0f}; // Fallback
    }

    Vec3 EarthView::vec3Normalize(Vec3 const& v) const
    {
        float len = vec3Length(v);
        if (len > 1e-6f)
            return Vec3{v.x / len, v.y / len, v.z / len};
        return Vec3{0.0f, 0.0f, 1.0f}; // Fallback
    }

    Vec3 EarthView::vec3Cross(Vec3 const& a, Vec3 const& b) const
    {
        return Vec3{
            a.y * b.z - a.z * b.y,
            a.z * b.x - a.x * b.z,
            a.x * b.y - a.y * b.x};
    }

    float EarthView::vec3Dot(Vec3 const& a, Vec3 const& b) const
    {
        return a.x * b.x + a.y * b.y + a.z * b.z;
    }

    float EarthView::vec3Length(Vec3 const& v) const
    {
        return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
    }

    void EarthView::syncCameraStates()
    {
        // Get current view state
        Vec3 currentPos = getCurrentCameraPosition();
        Vec3 currentTarget = getCurrentCameraTarget();
        float currentDistance = vec3Length(Vec3{currentPos.x - currentTarget.x, currentPos.y - currentTarget.y, currentPos.z - currentTarget.z});

        // Sync all camera states to maintain visual continuity
        switch (currentCameraMode)
        {
            case CameraMode::Turntable:
            {
                // Convert current view to orbit parameters
                orbitTarget = currentTarget;
                orbitDistance = currentDistance;

                // Calculate yaw/pitch from position relative to target
                Vec3 offset = Vec3{currentPos.x - currentTarget.x, currentPos.y - currentTarget.y, currentPos.z - currentTarget.z};
                orbitYaw = std::atan2(offset.x, offset.z);
                orbitPitch = std::asin(offset.y / currentDistance);
                break;
            }
            case CameraMode::Fly:
            {
                // Set fly position to current position
                flyPosition = currentPos;

                // Calculate rotation quaternion from view direction
                Vec3 forward = vec3Normalize(Vec3{currentTarget.x - currentPos.x, currentTarget.y - currentPos.y, currentTarget.z - currentPos.z});
                Vec3 right = vec3Normalize(vec3Cross(forward, Vec3{0.0f, 1.0f, 0.0f}));

                // Convert look-at vectors to quaternion (simplified)
                flyRotation = Quat{0.0f, 0.0f, 0.0f, 1.0f}; // Reset for now
                break;
            }
            case CameraMode::Pan:
            case CameraMode::Truck:
            {
                // Direct assignment
                panTruckPosition = currentPos;
                panTruckTarget = currentTarget;
                break;
            }
        }
    }

    void EarthView::startFocusRotateTo(Vec3 const& markerOnSphere)
    {
        // Compute desired yaw/pitch so that camera looks at markerOnSphere around current target
        Vec3 offset = Vec3{markerOnSphere.x - orbitTarget.x, markerOnSphere.y - orbitTarget.y, markerOnSphere.z - orbitTarget.z};
        float dist = vec3Length(offset);
        if (dist <= 1e-6f)
            return;
        float desiredYaw = std::atan2(offset.x, offset.z);
        float desiredPitch = std::asin(offset.y / dist);
        focusRotateActive = true;
        focusRotateStartTime = ImGui::GetTime();
        focusStartYaw = orbitYaw;
        focusEndYaw = desiredYaw;
        focusStartPitch = orbitPitch;
        focusEndPitch = desiredPitch;
    }

    void EarthView::updateFocusRotateAnimation()
    {
        if (!focusRotateActive)
            return;
        double t = (ImGui::GetTime() - focusRotateStartTime) / focusRotateDuration;
        if (t >= 1.0)
        {
            orbitYaw = focusEndYaw;
            orbitPitch = focusEndPitch;
            focusRotateActive = false;
            return;
        }
        float s = static_cast<float>(t);
        s = s * s * (3.0f - 2.0f * s);
        // Shortest angular interpolation for yaw
        float deltaYaw = focusEndYaw - focusStartYaw;
        if (deltaYaw > Mosaic::MathUtilities::Pi)
            deltaYaw -= Mosaic::MathUtilities::Tau;
        else if (deltaYaw < -Mosaic::MathUtilities::Pi)
            deltaYaw += Mosaic::MathUtilities::Tau;
        orbitYaw = focusStartYaw + deltaYaw * s;
        orbitPitch = focusStartPitch + (focusEndPitch - focusStartPitch) * s;
    }
}
