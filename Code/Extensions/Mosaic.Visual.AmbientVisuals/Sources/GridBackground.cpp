#include "GridBackground.hpp"
#include "AmbientVisualColorUtilities.hpp"

#include "Mosaic/Graphics/GraphicsUtilities.hpp"
#include "Mosaic/UI/Common.hpp"
#include "Mosaic/UI/ThemeManager.hpp"

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(GridBackgroundProvider)

    bool GridBackground::initialize()
    {
        lastUpdateTime = ImGui::GetTime();
        return true;
    }

    void GridBackground::finalize()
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

    void GridBackground::update(ImVec2 const& desiredSize)
    {
        ensureResources(desiredSize);
        double const now = ImGui::GetTime();
        if (lastUpdateTime == 0.0)
            lastUpdateTime = now;
        timeSec += static_cast<float>(now - lastUpdateTime);
        lastUpdateTime = now;
        renderToTexture();
    }

    void GridBackground::render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size)
    {
        if (!drawList || glTextureId == 0 || rtWidth == 0 || rtHeight == 0)
            return;
        ImVec2 p0 = origin;
        ImVec2 p1(origin.x + size.x, origin.y + size.y);
        drawList->AddImage(reinterpret_cast<void*>(static_cast<intptr_t>(glTextureId)), p0, p1);
    }

    void GridBackground::ensureResources(ImVec2 const& desiredSize)
    {
        int w = std::max(8, static_cast<int>(desiredSize.x));
        int h = std::max(8, static_cast<int>(desiredSize.y));
        bool needRecreate = (w != rtWidth) || (h != rtHeight) || glTextureId == 0 || glFbo == 0;

        if (glProgram == 0)
        {
            static char const* kVS = R"(#version 150
in vec2 aPos; out vec2 vUV; void main(){ vUV = aPos*0.5+0.5; gl_Position = vec4(aPos,0,1);} )";
            static char const* kFS = R"(#version 150
in vec2 vUV; out vec4 FragColor; uniform float uTime; uniform vec2 uResolution; uniform vec3 uAccent; uniform int uIsIso;

// Simple anti-aliased line function
float aaLine(float coord, float lineWidth) {
    float d = abs(fract(coord + 0.5) - 0.5);
    float lineHalf = lineWidth * 0.5;
    return smoothstep(lineHalf - fwidth(coord), lineHalf + fwidth(coord), d);
}

void main(){
    vec2 R = uResolution;
    vec2 uv = vUV;
    
    // Grid parameters
    float gridSize = 20.0;  // Size of grid cells in pixels
    float lineWidth = 0.05; // Line thickness
    
    // Convert to grid coordinates with animation
    vec2 gridPos = (uv * R) / gridSize;
    gridPos.x += uTime * 0.3;  // Horizontal scroll (right to left)
    gridPos.y += uTime * 0.2;  // Vertical scroll (down)
    
    // Create grid lines with anti-aliasing
    float lineX = 1.0 - aaLine(gridPos.x, lineWidth); // Vertical lines
    float lineY = 1.0 - aaLine(gridPos.y, lineWidth); // Horizontal lines
    
    // Combine lines
    float gridMask = max(lineX, lineY);
    
    // Distance from center for glow effect
    vec2 center = uv - 0.5;
    float dist = length(center);
    float centerGlow = clamp(1.0 / (0.5 + dist * 2.0), 0.0, 1.0);
    
    // Same beautiful color scheme as the original
    vec3 base = vec3(0.02, 0.02, 0.035);                    // Dark background
    vec3 lineCol = uAccent * 0.9 + vec3(0.15);             // Accent-tinted lines
    vec3 col = base + lineCol * (gridMask * 0.85 + centerGlow * 0.35);
    
    // Vignette effect (same as original)
    float vig = clamp(1.0 - dot(center, center) * 1.2, 0.2, 1.0);
    
    FragColor = vec4(col * vig, 1.0);
})";
            glProgram = Graphics::ShaderUtilities::createProgram(kVS, kFS);
        }

        if (needRecreate)
        {
            if (glTextureId)
                glDeleteTextures(1, &glTextureId);
            if (glFbo)
                glDeleteFramebuffers(1, &glFbo);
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

    void GridBackground::renderToTexture()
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

        ImVec4 accent = Theme::Accent();
        ImGuiStorage* storage = ImGui::GetStateStorage();
        ImGuiID key = ImGui::getID("__mosaic_aurora_color_mode");
        int modeInt = storage->GetInt(key, 0); // 0: accent; 2+ fixed palette
        accent = UI::AmbientVisual::EffectColorUtilities::getAccentColorForMode(modeInt, accent);
        int locTime = glGetUniformLocation(glProgram, "uTime");
        int locRes = glGetUniformLocation(glProgram, "uResolution");
        int locAccent = glGetUniformLocation(glProgram, "uAccent");
        int locIso = glGetUniformLocation(glProgram, "uIsIso");
        if (locTime >= 0)
            glUniform1f(locTime, timeSec);
        if (locRes >= 0)
            glUniform2f(locRes, static_cast<float>(rtWidth), static_cast<float>(rtHeight));
        if (locAccent >= 0)
            glUniform3f(locAccent, accent.x, accent.y, accent.z);
        // Simple 2D grid doesn't need style variants
        if (locIso >= 0)
            glUniform1i(locIso, 0);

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
