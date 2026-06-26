#include "RetrowaveBackground.hpp"
#include "AmbientVisualService.hpp"

#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/Graphics/GraphicsUtilities.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(RetrowaveBackgroundProvider)
    namespace
    {
        constexpr char const* VertexShader = R"(
            #version 330 core
            layout(location = 0) in vec2 aPos;
            out vec2 vScreenPos;
            
            void main()
            {
                vScreenPos = aPos;
                gl_Position = vec4(aPos, 0.0, 1.0);
            }
        )";

        constexpr char const* FragmentShader = R"(
            #version 330 core
            in vec2 vScreenPos;
            out vec4 FragColor;
            
            uniform vec2 uResolution;
            uniform float uTime;
            uniform float uGridSpeed;
            uniform float uSunPulse;
            uniform float uStarsSpeed;
            uniform float uGridSpacing;
            uniform int uGridLines;
            
            // Classic retrowave colors - darker background
            const vec3 SkyTop = vec3(0.01, 0.01, 0.04);         // Even darker blue/black
            const vec3 SkyBottom = vec3(0.4, 0.1, 0.3);         // Darker pink/magenta
            const vec3 SunColorOuter = vec3(1.0, 0.9, 0.4);     // Yellow/orange
            const vec3 SunColorInner = vec3(1.0, 0.5, 0.8);     // Pink for stripes
            const vec3 GridColor = vec3(0.9, 0.2, 0.9);         // Bright pink/purple
            const vec3 StarColor = vec3(1.0, 1.0, 1.0);         // White
            
            // Random function for stars
            float hash(vec2 p)
            {
                p = fract(p * vec2(123.34, 456.21));
                p += dot(p, p + 45.32);
                return fract(p.x * p.y);
            }
            
            // Draw stars scattered across the upper sky
            float drawStars(vec2 uv, float time)
            {
                vec2 starGrid = floor(uv * 15.0);
                vec2 starId = fract(uv * 15.0);
                
                float starValue = 0.0;
                
                // Check 9 neighboring cells for stars
                for(int y = -1; y <= 1; y++) {
                    for(int x = -1; x <= 1; x++) {
                        vec2 neighbor = vec2(float(x), float(y));
                        vec2 point = starGrid + neighbor;
                        
                        float starRandom = hash(point);
                        if(starRandom > 0.92) { // More stars
                            vec2 starPos = neighbor + hash(point + vec2(1.0, 2.0)) * 0.8 + 0.1;
                            float dist = length(starId - starPos);
                            
                            // Twinkling effect
                            float twinkle = 0.6 + 0.4 * sin(time * uStarsSpeed * 8.0 + starRandom * 6.28);
                            
                            // Star intensity based on distance
                            float starIntensity = smoothstep(0.08, 0.01, dist) * twinkle;
                            starValue = max(starValue, starIntensity);
                        }
                    }
                }
                
                return starValue;
            }
            
            // Draw the perfect circle sun with horizontal stripes
            vec3 drawSun(vec2 uv, float time, vec2 resolution)
            {
                // Sun positioned in upper portion (aspect ratio corrected coordinates)
                vec2 sunCenter = vec2(0.0, 0.3);
                
                float dist = length(uv - sunCenter);
                
                // Perfect circle sun with gentle pulsing
                float sunRadius = 0.15 + 0.005 * sin(time * uSunPulse);
                float sunMask = smoothstep(sunRadius + 0.01, sunRadius - 0.01, dist);
                
                if(sunMask <= 0.0) return vec3(0.0);
                
                // Animated horizontal stripes within the sun (moving upward, thinner lines)
                float stripePattern = sin((uv.y - sunCenter.y) * 80.0 + time * 15.0);
                float stripes = step(0.3, stripePattern); // Higher threshold for thinner lines
                
                // Mix sun colors based on stripes
                vec3 sunColor = mix(SunColorInner, SunColorOuter, stripes);
                
                return sunColor * sunMask;
            }
            
            // Draw the perspective grid floor
            float drawGrid(vec2 uv, float time)
            {
                // Horizon line - grid only appears below this
                float horizon = 0.0;
                
                // Only draw grid in bottom half (negative uv.y in corrected coordinates)
                if(uv.y > horizon) return 0.0;
                
                // Perspective depth calculation (use absolute value since we're working with negative Y)
                float depth = abs(uv.y) / (abs(uv.y) + 0.5);
                
                // Grid coordinates with perspective and animation
                vec2 gridCoord = vec2(
                    uv.x / depth,
                    (time * uGridSpeed * 2.0) + (1.0 / depth)
                );
                
                // Create grid pattern
                vec2 grid = abs(fract(gridCoord * 4.0) - 0.5);
                
                // Grid line thickness based on depth
                float lineThickness = 0.05 / max(depth, 0.1);
                float gridLines = max(
                    smoothstep(lineThickness, lineThickness * 0.5, grid.x),
                    smoothstep(lineThickness, lineThickness * 0.5, grid.y)
                );
                
                // Fade based on distance and screen edges
                float fade = 1.0 - smoothstep(0.0, 1.0, depth);
                fade *= smoothstep(-1.0, -0.3, uv.x) * smoothstep(1.0, 0.3, uv.x);
                fade *= smoothstep(0.0, -0.1, uv.y);  // Fade towards horizon (negative Y)
                
                return gridLines * fade;
            }
            
            void main()
            {
                vec2 uv = vScreenPos;
                
                // Apply aspect ratio correction to UV coordinates
                vec2 aspectUv = uv;
                float aspect = uResolution.x / uResolution.y;
                if (aspect > 1.0) {
                    // Wide screen: scale Y to maintain proportions
                    aspectUv.y /= aspect;
                } else {
                    // Tall screen: scale X to maintain proportions  
                    aspectUv.x *= aspect;
                }
                
                // Simple gradient: dark at top (+1), pink at bottom (-1)
                float gradientFactor = (-uv.y + 1.0) * 0.5; // +1→0, -1→1
                vec3 skyColor = mix(SkyTop, SkyBottom, gradientFactor);
                
                // Add stars to upper portion of sky (positive uv.y in corrected coordinates)
                if(uv.y > 0.1) {
                    float stars = drawStars(aspectUv, uTime);
                    skyColor += StarColor * stars * 0.8; // Increased brightness for darker background
                }
                
                // Draw the sun above horizon
                vec3 sunContribution = drawSun(aspectUv, uTime, uResolution);
                skyColor += sunContribution;
                
                // Draw the perspective grid on the floor (positive uv.y)
                float grid = drawGrid(aspectUv, uTime);
                skyColor = mix(skyColor, GridColor, grid * 0.5); // Reduced opacity for darker background
                
                // Add atmospheric glow around sun (subtle for darker background)
                vec2 sunCenter = vec2(0.0, 0.3);  // Corrected Y position (no longer flipped)
                float sunDist = length(aspectUv - sunCenter);
                float glow = exp(-sunDist * 1.5) * 0.1; // Reduced glow intensity
                skyColor += SunColorOuter * glow;
                
                FragColor = vec4(skyColor, 1.0);
            }
        )";
    }

    bool RetrowaveBackground::initialize()
    {
        return true;
    }

    void RetrowaveBackground::finalize()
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
    }

    void RetrowaveBackground::update(ImVec2 const& desiredSize)
    {
        ensureResources(desiredSize);
        updateAnimation();
    }

    void RetrowaveBackground::render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size)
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
            ImVec2(0, 1),
            ImVec2(1, 0)); // Flip Y coordinate to correct OpenGL texture orientation
    }

    void RetrowaveBackground::ensureResources(ImVec2 const& desiredSize)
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
                MOSAIC_LOG_ERROR("RetrowaveBackground", "Failed to create shader program");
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

            if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            {
                MOSAIC_LOG_ERROR("RetrowaveBackground", "Framebuffer not complete");
            }

            glBindFramebuffer(GL_FRAMEBUFFER, 0);
        }

        rtWidth = width;
        rtHeight = height;
    }

    void RetrowaveBackground::updateAnimation()
    {
        double currentTime = ImGui::GetTime();
        if (lastUpdateTime == 0.0)
        {
            lastUpdateTime = currentTime;
            return;
        }

        float deltaTime = static_cast<float>(currentTime - lastUpdateTime);
        lastUpdateTime = currentTime;

        // Get animation settings from settings service
        gridSpeed = ExtensionSettings::get<float>("retrowave.gridSpeed");
        sunPulseSpeed = ExtensionSettings::get<float>("retrowave.sunPulse");
        starsSpeed = ExtensionSettings::get<float>("retrowave.starsSpeed");
        gridSpacing = ExtensionSettings::get<float>("retrowave.gridSpacing");
        gridLinesCount = ExtensionSettings::get<int>("retrowave.gridLines");

        // Update animation time
        animationTime += deltaTime;
    }

    void RetrowaveBackground::renderToTexture()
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

        // Render to our framebuffer
        glBindFramebuffer(GL_FRAMEBUFFER, glFbo);
        glViewport(0, 0, rtWidth, rtHeight);

        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);

        glUseProgram(glProgram);

        // Set shader uniforms
        int resolutionLoc = glGetUniformLocation(glProgram, "uResolution");
        int timeLoc = glGetUniformLocation(glProgram, "uTime");
        int gridSpeedLoc = glGetUniformLocation(glProgram, "uGridSpeed");
        int sunPulseLoc = glGetUniformLocation(glProgram, "uSunPulse");
        int starsSpeedLoc = glGetUniformLocation(glProgram, "uStarsSpeed");
        int gridSpacingLoc = glGetUniformLocation(glProgram, "uGridSpacing");
        int gridLinesLoc = glGetUniformLocation(glProgram, "uGridLines");

        if (resolutionLoc >= 0)
            glUniform2f(resolutionLoc, static_cast<float>(rtWidth), static_cast<float>(rtHeight));
        if (timeLoc >= 0)
            glUniform1f(timeLoc, animationTime);
        if (gridSpeedLoc >= 0)
            glUniform1f(gridSpeedLoc, gridSpeed);
        if (sunPulseLoc >= 0)
            glUniform1f(sunPulseLoc, sunPulseSpeed);
        if (starsSpeedLoc >= 0)
            glUniform1f(starsSpeedLoc, starsSpeed);
        if (gridSpacingLoc >= 0)
            glUniform1f(gridSpacingLoc, gridSpacing);
        if (gridLinesLoc >= 0)
            glUniform1i(gridLinesLoc, gridLinesCount);

        // Render fullscreen quad
        glBindVertexArray(glVao);
        glDrawArrays(GL_TRIANGLES, 0, 6);

        // Restore OpenGL state
        glBindVertexArray(0);
        glBindFramebuffer(GL_FRAMEBUFFER, prevFbo);
        glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
        glUseProgram(0);
    }
}
