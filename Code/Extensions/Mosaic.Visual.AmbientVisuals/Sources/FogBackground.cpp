#include "FogBackground.hpp"
#include "AmbientVisualService.hpp"

#include "Mosaic/Core/AccentColor.hpp"
#include "Mosaic/Graphics/GraphicsUtilities.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/UI/ThemeManager.hpp"

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(FogBackgroundProvider)

    void FogBackground::finalize()
    {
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

        if (glProgram != 0)
        {
            glDeleteProgram(glProgram);
            glProgram = 0;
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
        rtWidth = 0;
        rtHeight = 0;
    }

    void FogBackground::update(ImVec2 const& desiredSize)
    {
        ensureResources(desiredSize);
    }

    void FogBackground::render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size)
    {
        if (glTextureId == 0 || rtWidth <= 0 || rtHeight <= 0)
        {
            return;
        }

        renderToTexture();

        // Render the texture to the background
        drawList->AddImage(
            reinterpret_cast<ImTextureID>(static_cast<uint64>(glTextureId)),
            origin,
            ImVec2(origin.x + size.x, origin.y + size.y),
            ImVec2(0, 1),
            ImVec2(1, 0) // Flip Y coordinate
        );
    }

    void FogBackground::ensureResources(ImVec2 const& desiredSize)
    {
        double const now = ImGui::GetTime();
        if (lastUpdateTime == 0.0)
        {
            lastUpdateTime = now;
        }

        double const deltaTime = now - lastUpdateTime;
        animationTime += static_cast<float>(deltaTime * 4.0); // 4x speed multiplier
        lastUpdateTime = now;

        int const newWidth = static_cast<int>(desiredSize.x);
        int const newHeight = static_cast<int>(desiredSize.y);

        if (newWidth <= 0 || newHeight <= 0)
        {
            return;
        }

        // Create/recreate resources if needed
        bool needsRecreation = false;
        if (glTextureId == 0 || rtWidth != newWidth || rtHeight != newHeight)
        {
            needsRecreation = true;
            rtWidth = newWidth;
            rtHeight = newHeight;

            // Clean up existing resources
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

            // Create texture
            glGenTextures(1, &glTextureId);
            glBindTexture(GL_TEXTURE_2D, glTextureId);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, rtWidth, rtHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

            // Create framebuffer
            glGenFramebuffers(1, &glFbo);
            glBindFramebuffer(GL_FRAMEBUFFER, glFbo);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, glTextureId, 0);

            // Note: Framebuffer status check removed

            glBindFramebuffer(GL_FRAMEBUFFER, 0);
        }

        // Create shader program if needed
        if (glProgram == 0)
        {
            const char* vertexShaderSource = R"(
                #version 330 core
                layout (location = 0) in vec2 aPos;
                
                void main()
                {
                    gl_Position = vec4(aPos.x, aPos.y, 0.0, 1.0);
                }
            )";

            const char* fragmentShaderSource = R"(
                #version 330 core
                out vec4 FragColor;
                
                uniform float uTime;
                uniform vec2 uResolution;
                uniform vec3 uColor1;
                uniform vec3 uColor2;
                uniform vec3 uColor3;
                uniform float uOpacity;
                
                float noise(vec2 p) {
                    return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453);
                }
                
                float smoothNoise(vec2 p) {
                    vec2 i = floor(p);
                    vec2 f = fract(p);
                    f = f * f * (3.0 - 2.0 * f);
                    
                    float a = noise(i);
                    float b = noise(i + vec2(1.0, 0.0));
                    float c = noise(i + vec2(0.0, 1.0));
                    float d = noise(i + vec2(1.0, 1.0));
                    
                    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
                }
                
                float fbm(vec2 p) {
                    float value = 0.0;
                    float amplitude = 0.5;

                    for(int i = 0; i < 4; i++) {
                        value += amplitude * smoothNoise(p);
                        p *= 2.0;
                        amplitude *= 0.5;
                    }

                    return value;
                }
                
                void main()
                {
                    vec2 uv = gl_FragCoord.xy / uResolution.xy;
                    vec2 p = uv * 4.0;
                    
                    float t = uTime * 0.3;
                    
                    // Create flowing aurora patterns
                    float aurora1 = fbm(p + vec2(t, t * 0.5));
                    float aurora2 = fbm(p + vec2(-t * 0.7, t * 0.3));
                    float aurora3 = fbm(p + vec2(t * 0.4, -t * 0.6));
                    
                    // Combine the patterns with different colors
                    vec3 color = vec3(0.0);
                    color += uColor1 * aurora1 * 0.6;
                    color += uColor2 * aurora2 * 0.4;
                    color += uColor3 * aurora3 * 0.3;
                    
                    // Add some shimmer
                    float shimmer = sin(uv.x * 20.0 + t) * sin(uv.y * 15.0 + t * 0.7) * 0.1;
                    color += shimmer * uColor1;
                    
                    // Apply some falloff from edges
                    float vignette = smoothstep(0.0, 0.3, uv.x) * smoothstep(1.0, 0.7, uv.x) * 
                                   smoothstep(0.0, 0.3, uv.y) * smoothstep(1.0, 0.7, uv.y);
                    color *= vignette;
                    
                    // Use opacity passed from CPU
                    FragColor = vec4(color, uOpacity);
                }
            )";

            glProgram = Graphics::ShaderUtilities::createProgram(vertexShaderSource, fragmentShaderSource);
            if (glProgram == 0)
            {
                return;
            }

            // Create fullscreen quad VAO/VBO
            float quadVertices[] = {
                -1.0f, 1.0f, -1.0f, -1.0f, 1.0f, -1.0f, 1.0f, 1.0f};

            glGenVertexArrays(1, &glVao);
            glGenBuffers(1, &glVbo);

            glBindVertexArray(glVao);
            glBindBuffer(GL_ARRAY_BUFFER, glVbo);
            glBufferData(GL_ARRAY_BUFFER, sizeof(quadVertices), quadVertices, GL_STATIC_DRAW);

            glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
            glEnableVertexAttribArray(0);
        }
    }

    void FogBackground::renderToTexture()
    {
        if (glProgram == 0 || glFbo == 0 || glVao == 0)
        {
            return;
        }

        // Save current state
        GLint prevFbo;
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFbo);
        GLint viewport[4];
        glGetIntegerv(GL_VIEWPORT, viewport);

        // Render to our framebuffer
        glBindFramebuffer(GL_FRAMEBUFFER, glFbo);
        glViewport(0, 0, rtWidth, rtHeight);

        glUseProgram(glProgram);
        glBindVertexArray(glVao);

        // Set uniforms
        glUniform1f(glGetUniformLocation(glProgram, "uTime"), animationTime);
        glUniform2f(glGetUniformLocation(glProgram, "uResolution"), static_cast<float>(rtWidth), static_cast<float>(rtHeight));

        // Get accent color from settings
        float color1[3] = {0.2f, 0.4f, 0.8f}; // default blue
        float color2[3] = {0.1f, 0.3f, 0.6f};
        float color3[3] = {0.3f, 0.2f, 0.7f};

        if (auto* settingsService = tryGetService<SettingsService>())
        {
            String colorMode = settingsService->get<String>("ui/accentColor");
            AccentColor accentColorEnum = AccentColorUtilities::fromString(colorMode);

            if (accentColorEnum == AccentColor::System || accentColorEnum == AccentColor::Theme)
            {
                // Use current accent color (system or theme)
                ImVec4 accentColor = ThemeManager::get().getAccentColor();
                color1[0] = accentColor.x * 0.8f;
                color1[1] = accentColor.y * 0.8f;
                color1[2] = accentColor.z * 0.8f;
                color2[0] = accentColor.x * 0.6f;
                color2[1] = accentColor.y * 0.6f;
                color2[2] = accentColor.z * 0.6f;
                color3[0] = accentColor.x * 1.0f;
                color3[1] = accentColor.y * 1.0f;
                color3[2] = accentColor.z * 1.0f;
            }
            else
            {
                // Use specific colors from centralized palette with variations for fog layers
                Math::Vector4 baseColor = AccentColorUtilities::getColor(accentColorEnum).toVector4();

                // Create three fog color variations based on the base accent color
                color1[0] = baseColor.data[0] * 0.8f;
                color1[1] = baseColor.data[1] * 0.8f;
                color1[2] = baseColor.data[2] * 0.8f;
                color2[0] = baseColor.data[0] * 0.6f;
                color2[1] = baseColor.data[1] * 0.6f;
                color2[2] = baseColor.data[2] * 0.6f;
                color3[0] = baseColor.data[0] * 1.0f;
                color3[1] = baseColor.data[1] * 1.0f;
                color3[2] = baseColor.data[2] * 1.0f;
            }
        }

        glUniform3f(glGetUniformLocation(glProgram, "uColor1"), color1[0], color1[1], color1[2]);
        glUniform3f(glGetUniformLocation(glProgram, "uColor2"), color2[0], color2[1], color2[2]);
        glUniform3f(glGetUniformLocation(glProgram, "uColor3"), color3[0], color3[1], color3[2]);

        // Determine opacity based on render mode
        float opacity = 0.7f; // Default background opacity

        // Try to get workspace effect service to check render mode
        if (auto* visualService = tryGetService<AmbientVisualService>())
        {
            if (visualService->isForegroundMode())
            {
                opacity = 0.3f; // More transparent in foreground mode
            }
        }

        glUniform1f(glGetUniformLocation(glProgram, "uOpacity"), opacity);

        // Draw fullscreen quad
        glDrawArrays(GL_TRIANGLE_FAN, 0, 4);

        // Restore state
        glBindFramebuffer(GL_FRAMEBUFFER, prevFbo);
        glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
        glUseProgram(0);
        glBindVertexArray(0);
    }

}
