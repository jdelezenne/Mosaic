#include "DotsBackground.hpp"
#include "AmbientVisualColorUtilities.hpp"

#include "Mosaic/Graphics/GraphicsUtilities.hpp"
#include "Mosaic/UI/Common.hpp"
#include "Mosaic/UI/ThemeManager.hpp"

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(DotsBackgroundProvider)
    bool DotsBackground::initialize()
    {
        return true;
    }

    void DotsBackground::finalize()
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

        if (glVbo != 0)
        {
            glDeleteBuffers(1, &glVbo);
            glVbo = 0;
        }

        if (glVao != 0)
        {
            glDeleteVertexArrays(1, &glVao);
            glVao = 0;
        }

        if (glProgram != 0)
        {
            glDeleteProgram(glProgram);
            glProgram = 0;
        }
        rtWidth = rtHeight = 0;
        animationTime = 0.0f;
        lastUpdateTime = 0.0;
    }

    void DotsBackground::update(ImVec2 const& desiredSize)
    {
        double const now = ImGui::GetTime();
        if (lastUpdateTime == 0.0)
        {
            lastUpdateTime = now;
        }

        double const deltaTime = now - lastUpdateTime;
        animationTime += static_cast<float>(deltaTime);
        lastUpdateTime = now;

        ensureResources(desiredSize);
        renderToTexture();
    }

    void DotsBackground::render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size)
    {
        if (glTextureId == 0)
        {
            return;
        }

        // Draw the rendered texture using ImGui
        ImDrawList* bgDrawList = ImGui::GetBackgroundDrawList();
        ImVec2 bottomRight = ImVec2(origin.x + size.x, origin.y + size.y);

        bgDrawList->AddImage(
            reinterpret_cast<ImTextureID>(static_cast<uint64>(glTextureId)),
            origin,
            bottomRight);
    }

    void DotsBackground::ensureResources(ImVec2 const& desiredSize)
    {
        int w = std::max(8, static_cast<int>(desiredSize.x));
        int h = std::max(8, static_cast<int>(desiredSize.y));
        bool needRecreate = (w != rtWidth) || (h != rtHeight) || glTextureId == 0 || glFbo == 0;

        if (glProgram == 0)
        {
            static char const* kVS = R"(#version 150
in vec2 aPos; 
out vec2 vUV; 
void main()
{ 
    vUV = aPos * 0.5 + 0.5; 
    gl_Position = vec4(aPos, 0, 1);
})";

            static char const* kFS = R"(#version 150
in vec2 vUV;
out vec4 FragColor;
uniform float uTime;
uniform vec2 uResolution;
uniform vec3 uAccentColor;
uniform vec3 uBackgroundColor;

// Hash function for pseudo-random values
float hash(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453123);
}

// Smooth noise function
float noise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i + vec2(0.0, 0.0)), hash(i + vec2(1.0, 0.0)), u.x),
               mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), u.x), u.y);
}

// Anti-aliased circle function
float circle(vec2 p, float radius) {
    float d = length(p) - radius;
    return 1.0 - smoothstep(0.0, fwidth(d), d);
}

void main() {
    vec2 uv = vUV;
    vec2 pixel = uv * uResolution;
    
    // Start with background color
    vec3 color = uBackgroundColor;
    
    // Large dots grid (background layer)
    float gridSize1 = 60.0;
    vec2 gridPos1 = pixel / gridSize1;
    vec2 gridId1 = floor(gridPos1);
    vec2 gridUv1 = fract(gridPos1) - 0.5;
    
    // Animate large dots with slow wave
    float wave1 = sin(uTime * 1.5 + dot(gridId1, vec2(0.3, 0.7))) * 0.5 + 0.5;
    float dotRadius1 = (2.0 + wave1 * 3.0) / gridSize1;
    float dot1 = circle(gridUv1, dotRadius1);
    float alpha1 = 0.15 + wave1 * 0.25;
    
    // Medium dots grid (middle layer)
    float gridSize2 = 40.0;
    vec2 gridPos2 = pixel / gridSize2 + vec2(uTime * 0.05, uTime * 0.03);
    vec2 gridId2 = floor(gridPos2);
    vec2 gridUv2 = fract(gridPos2) - 0.5;
    
    // Animate medium dots with faster wave
    float wave2 = sin(uTime * 2.5 + dot(gridId2, vec2(0.5, 0.2))) * 0.5 + 0.5;
    float dotRadius2 = (1.5 + wave2 * 2.0) / gridSize2;
    float dot2 = circle(gridUv2, dotRadius2);
    float alpha2 = 0.2 + wave2 * 0.3;
    
    // Small dots grid (foreground layer)
    float gridSize3 = 25.0;
    vec2 gridPos3 = pixel / gridSize3 + vec2(uTime * -0.08, uTime * 0.06);
    vec2 gridId3 = floor(gridPos3);
    vec2 gridUv3 = fract(gridPos3) - 0.5;
    
    // Animate small dots with fastest wave
    float wave3 = sin(uTime * 4.0 + dot(gridId3, vec2(0.7, 0.4))) * 0.5 + 0.5;
    float dotRadius3 = (0.8 + wave3 * 1.5) / gridSize3;
    float dot3 = circle(gridUv3, dotRadius3);
    float alpha3 = 0.25 + wave3 * 0.35;
    
    // Add some variety with hash-based offsets
    float randomOffset1 = hash(gridId1) * 0.3;
    float randomOffset2 = hash(gridId2) * 0.4;
    float randomOffset3 = hash(gridId3) * 0.5;
    
    alpha1 *= (0.7 + randomOffset1);
    alpha2 *= (0.6 + randomOffset2);
    alpha3 *= (0.5 + randomOffset3);
    
    // Distance from center for glow effect
    vec2 center = uv - 0.5;
    float dist = length(center);
    float centerGlow = 1.0 / (1.0 + dist * 1.5);
    
    // Apply glow to dots
    dot1 *= (0.8 + centerGlow * 0.4);
    dot2 *= (0.7 + centerGlow * 0.5);
    dot3 *= (0.6 + centerGlow * 0.6);
    
    // Combine layers with accent color
    vec3 dotColor = uAccentColor;
    float totalDots = dot1 * alpha1 + dot2 * alpha2 + dot3 * alpha3;
    
    // Add subtle noise-based variation
    float noisePattern = noise(uv * 8.0 + uTime * 0.1) * 0.1;
    totalDots += noisePattern;
    
    // Mix with background
    color = mix(color, dotColor, clamp(totalDots, 0.0, 1.0));
    
    // Vignette effect (same style as other effects)
    float vignette = clamp(1.0 - dot(center, center) * 1.2, 0.2, 1.0);
    
    FragColor = vec4(color * vignette, 1.0);
})";
            glProgram = Graphics::ShaderUtilities::createProgram(kVS, kFS);
        }

        if (needRecreate)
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

            rtWidth = w;
            rtHeight = h;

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
        }
    }

    void DotsBackground::renderToTexture()
    {
        if (glFbo == 0 || glProgram == 0)
        {
            return;
        }

        // Save OpenGL state
        GLint prevFbo = 0;
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFbo);
        GLint viewport[4];
        glGetIntegerv(GL_VIEWPORT, viewport);
        GLboolean prevBlend = glIsEnabled(GL_BLEND);

        // Set up for rendering
        glBindFramebuffer(GL_FRAMEBUFFER, glFbo);
        glViewport(0, 0, rtWidth, rtHeight);
        glDisable(GL_BLEND);
        glUseProgram(glProgram);

        // Get theme colors
        ImVec4 accentColor = Theme::Accent();
        ImVec4 backgroundColor = Theme::WindowBackground();

        // Support for color palette system using centralized AccentColorUtilities
        ImGuiStorage* storage = ImGui::GetStateStorage();
        ImGuiID key = ImGui::getID("__mosaic_aurora_color_mode");
        int modeInt = storage->GetInt(key, 0); // 0: accent; 2+ fixed palette
        accentColor = UI::AmbientVisual::EffectColorUtilities::getAccentColorForMode(modeInt, accentColor);

        // Set shader uniforms
        int locTime = glGetUniformLocation(glProgram, "uTime");
        int locRes = glGetUniformLocation(glProgram, "uResolution");
        int locAccent = glGetUniformLocation(glProgram, "uAccentColor");
        int locBackground = glGetUniformLocation(glProgram, "uBackgroundColor");

        if (locTime >= 0)
            glUniform1f(locTime, animationTime);
        if (locRes >= 0)
            glUniform2f(locRes, static_cast<float>(rtWidth), static_cast<float>(rtHeight));
        if (locAccent >= 0)
            glUniform3f(locAccent, accentColor.x, accentColor.y, accentColor.z);
        if (locBackground >= 0)
            glUniform3f(locBackground, backgroundColor.x, backgroundColor.y, backgroundColor.z);

        // Render fullscreen quad
        glBindVertexArray(glVao);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glBindVertexArray(0);

        // Restore OpenGL state
        if (prevBlend)
            glEnable(GL_BLEND);
        else
            glDisable(GL_BLEND);
        glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(prevFbo));
        glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    }
}
