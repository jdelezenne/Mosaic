#include "AuroraBackground.hpp"
#include "AmbientVisualService.hpp"

#include "Mosaic/Graphics/GraphicsUtilities.hpp"
#include "Mosaic/UI/Common.hpp"
#include "Mosaic/UI/ThemeManager.hpp"

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(AuroraBackgroundProvider)
    void AuroraBackground::finalize()
    {
        if (glTextureId)
        {
            glDeleteTextures(1, &glTextureId);
            glTextureId = 0;
        }

        if (glFbo)
        {
            glDeleteFramebuffers(1, &glFbo);
            glFbo = 0;
        }

        if (glProgram)
        {
            glDeleteProgram(glProgram);
            glProgram = 0;
        }

        if (glVao)
        {
            glDeleteVertexArrays(1, &glVao);
            glVao = 0;
        }

        if (glVbo)
        {
            glDeleteBuffers(1, &glVbo);
            glVbo = 0;
        }
        rtWidth = rtHeight = 0;
        animationTime = 0.0f;
        lastUpdateTime = 0.0;
    }

    void AuroraBackground::ensureResources(ImVec2 const& desiredSize)
    {
        double const now = ImGui::GetTime();
        if (lastUpdateTime == 0.0)
        {
            lastUpdateTime = now;
        }
        float const dt = static_cast<float>(now - lastUpdateTime);
        lastUpdateTime = now;
        animationTime += dt * 1.5f; // Slower, more graceful movement

        int const w = std::max(8, static_cast<int>(desiredSize.x));
        int const h = std::max(8, static_cast<int>(desiredSize.y));

        bool needRecreate = (w != rtWidth) || (h != rtHeight) || glTextureId == 0 || glFbo == 0;

        if (glProgram == 0)
        {
            // GL 3.2 core (Mac compatible)
            static char const* kVS = R"(#version 150
            in vec2 position;
            out vec2 fragCoord;
            void main() {
                fragCoord = position * 0.5 + 0.5;
                gl_Position = vec4(position, 0.0, 1.0);
            })";

            static char const* kFS = R"(#version 150
            in vec2 fragCoord;
            out vec4 fragColor;
            
            uniform float uTime;
            uniform vec2 uResolution;
            uniform vec3 uColor1;
            uniform vec3 uColor2;
            uniform vec3 uColor3;
            uniform vec3 uBackgroundColor;
            
            // Noise function for organic aurora patterns
            float noise(vec2 p) {
                return sin(p.x * 12.9898 + p.y * 78.233) * 43758.5453;
            }
            
            float smoothNoise(vec2 p) {
                vec2 i = floor(p);
                vec2 f = fract(p);
                f = f * f * (3.0 - 2.0 * f);
                
                float a = fract(noise(i));
                float b = fract(noise(i + vec2(1.0, 0.0)));
                float c = fract(noise(i + vec2(0.0, 1.0)));
                float d = fract(noise(i + vec2(1.0, 1.0)));
                
                return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
            }
            
            void main() {
                vec2 uv = fragCoord;
                vec2 pos = (uv - 0.5) * 2.0;
                
                float t = uTime * 0.3;
                
                // Create layered aurora waves
                float wave1 = sin(pos.x * 1.5 + t + smoothNoise(pos * 2.0 + t * 0.1) * 2.0);
                float wave2 = sin(pos.x * 2.2 + t * 1.3 + smoothNoise(pos * 1.5 - t * 0.15) * 1.5);
                float wave3 = sin(pos.x * 0.8 + t * 0.7 + smoothNoise(pos * 3.0 + t * 0.05) * 3.0);
                
                // Height falloff for aurora curtains
                float heightFalloff = exp(-abs(pos.y - wave1 * 0.3 - wave2 * 0.2) * 3.0);
                heightFalloff += exp(-abs(pos.y - wave2 * 0.4 - wave3 * 0.1) * 4.0) * 0.7;
                heightFalloff += exp(-abs(pos.y - wave3 * 0.2) * 5.0) * 0.5;
                
                // Color mixing based on height and waves
                vec3 color = vec3(0.0);
                color += uColor1 * heightFalloff * (0.5 + 0.5 * sin(t + pos.x * 2.0));
                color += uColor2 * heightFalloff * 0.7 * (0.5 + 0.5 * sin(t * 1.2 + pos.x * 1.5));
                color += uColor3 * heightFalloff * 0.4 * (0.5 + 0.5 * sin(t * 0.8 + pos.x * 2.5));
                
                // Add shimmering effect
                float shimmer = smoothNoise(pos * 10.0 + t * 2.0) * 0.1;
                color += shimmer * heightFalloff;
                
                // Blend with background
                vec3 finalColor = mix(uBackgroundColor, color, heightFalloff * 0.8);
                
                fragColor = vec4(finalColor, 1.0);
            })";

            glProgram = Graphics::ShaderUtilities::createProgram(kVS, kFS);
            if (glProgram == 0)
            {
                return;
            }
        }

        if (needRecreate)
        {
            // Clean up old resources
            if (glTextureId)
                glDeleteTextures(1, &glTextureId);
            if (glFbo)
                glDeleteFramebuffers(1, &glFbo);

            rtWidth = w;
            rtHeight = h;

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

            // Note: Framebuffer status check removed

            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glBindTexture(GL_TEXTURE_2D, 0);
        }
    }

    void AuroraBackground::renderToTexture()
    {
        if (glProgram == 0 || glFbo == 0 || rtWidth <= 0 || rtHeight <= 0)
            return;

        // Save current OpenGL state
        GLint oldFbo, oldViewport[4];
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &oldFbo);
        glGetIntegerv(GL_VIEWPORT, oldViewport);

        // Clear with themed background color
        ImVec4 bgColor = ThemeManager::get().getWindowBackgroundColor();
        glClearColor(bgColor.x, bgColor.y, bgColor.z, bgColor.w);

        // Render to our texture
        glBindFramebuffer(GL_FRAMEBUFFER, glFbo);
        glViewport(0, 0, rtWidth, rtHeight);
        glClear(GL_COLOR_BUFFER_BIT);

        glUseProgram(glProgram);

        // Set uniforms
        glUniform1f(glGetUniformLocation(glProgram, "uTime"), animationTime);
        glUniform2f(glGetUniformLocation(glProgram, "uResolution"), static_cast<float>(rtWidth), static_cast<float>(rtHeight));

        // Use accent color from theme
        ImVec4 accentColor = ThemeManager::get().getAccentColor();

        // Create aurora color palette based on accent color
        float baseR = accentColor.x, baseG = accentColor.y, baseB = accentColor.z;

        // Color variations for aurora layers
        float color1R = baseR * 0.8f, color1G = baseG * 1.2f, color1B = baseB * 1.1f;
        float color2R = baseR * 1.3f, color2G = baseG * 0.7f, color2B = baseB * 0.9f;
        float color3R = baseR * 0.6f, color3G = baseG * 0.9f, color3B = baseB * 1.4f;

        glUniform3f(glGetUniformLocation(glProgram, "uColor1"), color1R, color1G, color1B);
        glUniform3f(glGetUniformLocation(glProgram, "uColor2"), color2R, color2G, color2B);
        glUniform3f(glGetUniformLocation(glProgram, "uColor3"), color3R, color3G, color3B);
        glUniform3f(glGetUniformLocation(glProgram, "uBackgroundColor"), bgColor.x, bgColor.y, bgColor.z);

        // Draw fullscreen quad
        static bool bufferSetup = false;
        static unsigned int quadVAO = 0;
        if (!bufferSetup)
        {
            float quadVertices[] = {
                -1.0f, -1.0f, 1.0f, -1.0f, -1.0f, 1.0f, 1.0f, 1.0f};

            unsigned int quadVBO;
            glGenVertexArrays(1, &quadVAO);
            glGenBuffers(1, &quadVBO);

            glBindVertexArray(quadVAO);
            glBindBuffer(GL_ARRAY_BUFFER, quadVBO);
            glBufferData(GL_ARRAY_BUFFER, sizeof(quadVertices), quadVertices, GL_STATIC_DRAW);

            glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
            glEnableVertexAttribArray(0);

            bufferSetup = true;
        }

        glBindVertexArray(quadVAO);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

        // Restore OpenGL state
        glBindFramebuffer(GL_FRAMEBUFFER, oldFbo);
        glViewport(oldViewport[0], oldViewport[1], oldViewport[2], oldViewport[3]);
        glUseProgram(0);
        glBindVertexArray(0);
    }

    void AuroraBackground::render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size)
    {
        ensureResources(size);
        renderToTexture();

        if (glTextureId != 0)
        {
            ImVec2 bottomRight = ImVec2(origin.x + size.x, origin.y + size.y);
            drawList->AddImage(reinterpret_cast<ImTextureID>(static_cast<uint64>(glTextureId)),
                               origin,
                               bottomRight);
        }
    }
}
