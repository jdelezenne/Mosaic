#include "BreathingBackground.hpp"

#include "Mosaic/Graphics/GraphicsUtilities.hpp"
#include "Mosaic/UI/Common.hpp"
#include "Mosaic/UI/ThemeManager.hpp"

#include <algorithm>
#include <cmath>

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(BreathingBackgroundProvider)
    bool BreathingBackground::initialize()
    {
        lastUpdateTime = ImGui::GetTime();
        return true;
    }

    void BreathingBackground::finalize()
    {
        if (glTextureId)
        {
            GLuint id = glTextureId;
            glDeleteTextures(1, &id);
            glTextureId = 0;
        }

        if (glFbo)
        {
            GLuint id = glFbo;
            glDeleteFramebuffers(1, &id);
            glFbo = 0;
        }

        if (glProgram)
        {
            glDeleteProgram(glProgram);
            glProgram = 0;
        }

        if (glVao)
        {
            GLuint id = glVao;
            glDeleteVertexArrays(1, &id);
            glVao = 0;
        }

        if (glVbo)
        {
            GLuint id = glVbo;
            glDeleteBuffers(1, &id);
            glVbo = 0;
        }
        rtWidth = rtHeight = 0;
    }

    void BreathingBackground::update(ImVec2 const& desiredSize)
    {
        ensureResources(desiredSize);
        double const now = ImGui::GetTime();
        if (lastUpdateTime == 0.0)
            lastUpdateTime = now;
        timeSec += static_cast<float>(now - lastUpdateTime);
        lastUpdateTime = now;
        renderToTexture();
    }

    void BreathingBackground::render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size)
    {
        if (drawList == nullptr || glTextureId == 0)
            return;

        ImVec2 const topRight(origin.x + size.x, origin.y);
        ImVec2 const bottomLeft(origin.x, origin.y + size.y);
        ImVec2 const bottomRight(origin.x + size.x, origin.y + size.y);

        drawList->AddImageQuad(
            static_cast<ImTextureID>(glTextureId),
            origin,
            topRight,
            bottomRight,
            bottomLeft,
            ImVec2(0, 0),
            ImVec2(1, 0),
            ImVec2(1, 1),
            ImVec2(0, 1));
    }

    void BreathingBackground::ensureResources(ImVec2 const& desiredSize)
    {
        int w = std::max(8, static_cast<int>(desiredSize.x));
        int h = std::max(8, static_cast<int>(desiredSize.y));
        bool needRecreate = (w != rtWidth) || (h != rtHeight) || glTextureId == 0 || glFbo == 0;

        if (glProgram == 0)
        {
            static char const* kVS = R"(#version 150
in vec2 aPos;
out vec2 vUV;
void main(){
    vUV = aPos * 0.5 + 0.5;
    gl_Position = vec4(aPos, 0.0, 1.0);
})";

            static char const* kFS = R"(#version 150
in vec2 vUV;
out vec4 FragColor;
uniform float uTime;
uniform vec2 uResolution;
uniform vec3 uAccent;
uniform vec3 uSecondary;
uniform vec3 uTertiary;

// Simple noise function for organic variation
float hash(vec2 p){ return fract(sin(dot(p, vec2(127.1,311.7))) * 43758.5453123); }
float noise(vec2 p){
    vec2 i = floor(p);
    vec2 f = fract(p);
    float a = hash(i);
    float b = hash(i + vec2(1.0, 0.0));
    float c = hash(i + vec2(0.0, 1.0));
    float d = hash(i + vec2(1.0, 1.0));
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(a, b, u.x) + (c - a) * u.y * (1.0 - u.x) + (d - b) * u.x * u.y;
}

void main(){
    vec2 uv = vUV;
    vec2 p = (uv * uResolution) / max(uResolution.x, uResolution.y);
    float t = uTime * 0.08; // Gentle breathing rhythm
    
    // Primary breathing wave - slow, gentle pulsing
    float breathe = sin(t * 2.0) * 0.5 + 0.5;
    breathe = smoothstep(0.0, 1.0, breathe); // Smooth breathing curve
    
    // Secondary gentle variation with noise
    float variation = noise(p * 1.5 + vec2(t * 0.5, t * 0.3)) * 0.3 + 0.7;
    
    // Radial gradient from center with breathing modulation
    vec2 center = vec2(0.5, 0.5);
    float distFromCenter = length(uv - center);
    float radialGradient = 1.0 - smoothstep(0.0, 0.8, distFromCenter);
    
    // Combine breathing with radial gradient and variation
    float intensity = radialGradient * breathe * variation;
    
    // Create organic color mixing based on position and time
    float colorPhase = sin(t * 1.5 + distFromCenter * 3.0) * 0.5 + 0.5;
    
    // Mix colors organically
    vec3 color1 = mix(uSecondary, uAccent, intensity);
    vec3 color2 = mix(uTertiary, uSecondary, intensity);
    vec3 finalColor = mix(color1, color2, colorPhase);
    
    // Subtle vignette
    float vignette = 1.0 - distFromCenter * 0.6;
    vignette = clamp(vignette, 0.2, 1.0);
    
    finalColor *= vignette;
    FragColor = vec4(finalColor, 1.0);
})";

            glProgram = Graphics::ShaderUtilities::createProgram(kVS, kFS);
        }

        if (needRecreate)
        {
            if (glTextureId)
            {
                GLuint id = glTextureId;
                glDeleteTextures(1, &id);
            }

            if (glFbo)
            {
                GLuint id = glFbo;
                glDeleteFramebuffers(1, &id);
            }

            glGenTextures(1, &glTextureId);
            glBindTexture(GL_TEXTURE_2D, glTextureId);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, w, h, 0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glBindTexture(GL_TEXTURE_2D, 0);

            glGenFramebuffers(1, &glFbo);
            glBindFramebuffer(GL_FRAMEBUFFER, glFbo);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, glTextureId, 0);
            glBindFramebuffer(GL_FRAMEBUFFER, 0);

            rtWidth = w;
            rtHeight = h;

            if (glVao == 0)
            {
                glGenVertexArrays(1, &glVao);
                glGenBuffers(1, &glVbo);
                glBindVertexArray(glVao);
                glBindBuffer(GL_ARRAY_BUFFER, glVbo);

                // Full-screen triangle
                static float const vertices[] = {-1.0f, -1.0f, 3.0f, -1.0f, -1.0f, 3.0f};
                glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
                glEnableVertexAttribArray(0);
                glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
                glBindVertexArray(0);
                glBindBuffer(GL_ARRAY_BUFFER, 0);
            }
        }
    }

    void BreathingBackground::renderToTexture()
    {
        if (glFbo == 0 || glProgram == 0)
            return;

        GLint prevFbo = 0;
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFbo);
        GLint viewport[4];
        glGetIntegerv(GL_VIEWPORT, viewport);
        GLboolean prevBlend = glIsEnabled(GL_BLEND);

        glBindFramebuffer(GL_FRAMEBUFFER, glFbo);
        glViewport(0, 0, rtWidth, rtHeight);
        glDisable(GL_BLEND);

        glUseProgram(glProgram);

        ImGuiStorage* storage = ImGui::GetStateStorage();
        ImGuiID key = ImGui::getID("__mosaic_aurora_color_mode");
        int modeInt = storage->GetInt(key, 0); // 0: accent, 1: multicolor, 2+: palette

        // Generate colors similar to Aurora's system
        ImVec4 a = Theme::Accent();
        ImVec4 s = a;
        ImVec4 t = a;
        switch (modeInt)
        {
            default: // accent
                s = ImVec4(a.x * 0.7f, a.y * 0.7f, a.z * 0.8f, 1.0f);
                t = ImVec4(a.x * 0.5f, a.y * 0.5f, a.z * 0.7f, 1.0f);
                break;
            case 1: // multicolor
            {
                float h = fmodf(timeSec * 0.05f, 1.0f);
                auto hsv = [&](float H, float S, float V)
                {
                    float C = V * S;
                    float X = C * (1.0f - fabsf(fmodf(H * 6.0f, 2.0f) - 1.0f));
                    float m = V - C;
                    float r = 0, g = 0, b = 0;
                    int hi = int(H * 6.0f) % 6;
                    switch (hi)
                    {
                        case 0:
                            r = C;
                            g = X;
                            break;
                        case 1:
                            r = X;
                            g = C;
                            break;
                        case 2:
                            g = C;
                            b = X;
                            break;
                        case 3:
                            g = X;
                            b = C;
                            break;
                        case 4:
                            r = X;
                            b = C;
                            break;
                        case 5:
                            r = C;
                            b = X;
                            break;
                    }

                    return ImVec4(r + m, g + m, b + m, 1.0f);
                };
                a = hsv(h, 0.6f, 0.9f);
                s = hsv(fmodf(h + 0.2f, 1.0f), 0.6f, 0.8f);
                t = hsv(fmodf(h + 0.4f, 1.0f), 0.6f, 0.7f);
                break;
            }
            case 2:
                s = ImVec4(0.2f, 0.6f, 0.9f, 1.0f);
                t = ImVec4(0.1f, 0.4f, 0.8f, 1.0f);
                a = ImVec4(0.3f, 0.7f, 1.0f, 1.0f);
                break; // blue
            case 3:
                s = ImVec4(0.6f, 0.4f, 0.9f, 1.0f);
                t = ImVec4(0.5f, 0.3f, 0.8f, 1.0f);
                a = ImVec4(0.7f, 0.5f, 1.0f, 1.0f);
                break; // purple
            case 4:
                s = ImVec4(0.9f, 0.4f, 0.7f, 1.0f);
                t = ImVec4(0.8f, 0.3f, 0.6f, 1.0f);
                a = ImVec4(1.0f, 0.5f, 0.8f, 1.0f);
                break; // pink
            case 5:
                s = ImVec4(0.9f, 0.4f, 0.4f, 1.0f);
                t = ImVec4(0.8f, 0.3f, 0.3f, 1.0f);
                a = ImVec4(1.0f, 0.5f, 0.5f, 1.0f);
                break; // red
            case 6:
                s = ImVec4(0.9f, 0.7f, 0.3f, 1.0f);
                t = ImVec4(0.8f, 0.6f, 0.2f, 1.0f);
                a = ImVec4(1.0f, 0.8f, 0.4f, 1.0f);
                break; // orange
            case 7:
                s = ImVec4(0.9f, 0.8f, 0.3f, 1.0f);
                t = ImVec4(0.8f, 0.7f, 0.2f, 1.0f);
                a = ImVec4(1.0f, 0.9f, 0.4f, 1.0f);
                break; // yellow
            case 8:
                s = ImVec4(0.4f, 0.8f, 0.4f, 1.0f);
                t = ImVec4(0.3f, 0.7f, 0.3f, 1.0f);
                a = ImVec4(0.5f, 0.9f, 0.5f, 1.0f);
                break; // green
            case 9:
                s = ImVec4(0.6f, 0.6f, 0.6f, 1.0f);
                t = ImVec4(0.5f, 0.5f, 0.5f, 1.0f);
                a = ImVec4(0.7f, 0.7f, 0.7f, 1.0f);
                break; // gray
        }

        // Set uniforms
        int locTime = glGetUniformLocation(glProgram, "uTime");
        int locRes = glGetUniformLocation(glProgram, "uResolution");
        int locAccent = glGetUniformLocation(glProgram, "uAccent");
        int locSecondary = glGetUniformLocation(glProgram, "uSecondary");
        int locTertiary = glGetUniformLocation(glProgram, "uTertiary");

        if (locTime >= 0)
            glUniform1f(locTime, timeSec);
        if (locRes >= 0)
            glUniform2f(locRes, static_cast<float>(rtWidth), static_cast<float>(rtHeight));
        if (locAccent >= 0)
            glUniform3f(locAccent, a.x, a.y, a.z);
        if (locSecondary >= 0)
            glUniform3f(locSecondary, s.x, s.y, s.z);
        if (locTertiary >= 0)
            glUniform3f(locTertiary, t.x, t.y, t.z);

        glBindVertexArray(glVao);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glBindVertexArray(0);

        if (prevBlend)
            glEnable(GL_BLEND);
        else
            glDisable(GL_BLEND);
        glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(prevFbo));
        glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    }

}
