#include "VoronoiBackground.hpp"
#include "AmbientVisualColorUtilities.hpp"

#include "Mosaic/Graphics/GraphicsUtilities.hpp"
#include "Mosaic/UI/Common.hpp"
#include "Mosaic/UI/ThemeManager.hpp"

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(VoronoiBackgroundProvider)
    bool VoronoiBackground::initialize()
    {
        return true;
    }

    void VoronoiBackground::finalize()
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

    void VoronoiBackground::update(ImVec2 const& desiredSize)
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

    void VoronoiBackground::render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size)
    {
        if (glTextureId == 0)
        {
            return;
        }

        // Draw the rendered texture using ImGui
        ImVec2 bottomRight = ImVec2(origin.x + size.x, origin.y + size.y);

        drawList->AddImage(
            reinterpret_cast<ImTextureID>(static_cast<uint64>(glTextureId)),
            origin,
            bottomRight);
    }

    void VoronoiBackground::ensureResources(ImVec2 const& desiredSize)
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

// Number of Voronoi seed points
#define NUM_POINTS 12

// Hash function for pseudo-random values
float hash(float n) {
    return fract(sin(n) * 43758.5453123);
}

vec2 hash2(float n) {
    return fract(sin(vec2(n, n + 1.0)) * vec2(43758.5453123, 22578.1459123));
}

// Generate animated Voronoi seed points
vec2 getVoronoiPoint(int i) {
    float id = float(i);
    
    // Base position with hash
    vec2 basePos = hash2(id * 7.13) * 0.8 + 0.1; // Keep points away from edges
    
    // Add smooth circular motion with different frequencies
    float freq1 = 0.3 + hash(id * 3.17) * 0.4; // 0.3 to 0.7
    float freq2 = 0.2 + hash(id * 5.23) * 0.3; // 0.2 to 0.5
    float phase1 = hash(id * 11.47) * 6.28318; // Random phase
    float phase2 = hash(id * 13.71) * 6.28318;
    
    // Circular motion with different radii and speeds
    float radius1 = 0.08 + hash(id * 17.89) * 0.12; // 0.08 to 0.20
    float radius2 = 0.04 + hash(id * 19.91) * 0.08; // 0.04 to 0.12
    
    vec2 motion1 = vec2(
        cos(uTime * freq1 + phase1) * radius1,
        sin(uTime * freq1 + phase1) * radius1
    );
    
    vec2 motion2 = vec2(
        cos(uTime * freq2 + phase2) * radius2,
        sin(uTime * freq2 + phase2) * radius2
    );
    
    // Combine base position with smooth motions
    return basePos + motion1 + motion2;
}

// Smooth minimum function for organic blending
float smin(float a, float b, float k) {
    float h = clamp(0.5 + 0.5 * (b - a) / k, 0.0, 1.0);
    return mix(b, a, h) - k * h * (1.0 - h);
}

void main() {
    vec2 uv = vUV;
    vec2 pixel = uv * uResolution;
    
    // Find distances to all Voronoi points
    float minDist1 = 1000.0; // Closest distance
    float minDist2 = 1000.0; // Second closest distance
    int closestId = 0;
    
    for (int i = 0; i < NUM_POINTS; i++) {
        vec2 point = getVoronoiPoint(i) * uResolution;
        float dist = distance(pixel, point);
        
        if (dist < minDist1) {
            minDist2 = minDist1;
            minDist1 = dist;
            closestId = i;
        } else if (dist < minDist2) {
            minDist2 = dist;
        }
    }
    
    // Normalize distances
    minDist1 /= min(uResolution.x, uResolution.y);
    minDist2 /= min(uResolution.x, uResolution.y);
    
    // Create multiple visual layers
    
    // Layer 1: Classic Voronoi cells with smooth edges
    float cellEdge = smoothstep(0.002, 0.008, minDist2 - minDist1);
    float cellCenter = 1.0 - smoothstep(0.0, 0.3, minDist1);
    
    // Layer 2: Distance field glow
    float distField = 1.0 / (1.0 + minDist1 * 8.0);
    
    // Layer 3: Organic blending between cells
    float edgeGlow = smoothstep(0.0, 0.02, minDist2 - minDist1);
    edgeGlow = 1.0 - edgeGlow;
    edgeGlow *= 0.4;
    
    // Generate unique color for each cell based on closest point ID
    float colorHash = hash(float(closestId) * 7.919);
    vec3 cellColor = uAccentColor;
    
    // Vary cell colors slightly for variety
    cellColor.r += (hash(float(closestId) * 3.17) - 0.5) * 0.3;
    cellColor.g += (hash(float(closestId) * 5.23) - 0.5) * 0.3;
    cellColor.b += (hash(float(closestId) * 7.31) - 0.5) * 0.3;
    cellColor = clamp(cellColor, 0.0, 1.0);
    
    // Create pulsing effect for each cell
    float pulse = sin(uTime * 2.0 + colorHash * 6.28318) * 0.5 + 0.5;
    cellColor *= (0.7 + pulse * 0.4);
    
    // Start with background
    vec3 color = uBackgroundColor;
    
    // Add cell centers with stronger glow
    color = mix(color, cellColor, cellCenter * 0.6);
    
    // Add distance field glow
    color = mix(color, cellColor, distField * 0.3);
    
    // Add edge highlights
    color = mix(color, cellColor * 1.5, edgeGlow);
    
    // Add bright edges between cells
    vec3 edgeColor = mix(cellColor, vec3(1.0), 0.6); // Brighter edge color
    color = mix(color, edgeColor, (1.0 - cellEdge) * 0.4);
    
    // Add some organic noise for texture
    float noise1 = hash(dot(uv * 47.0, vec2(127.1, 311.7)));
    float noise2 = hash(dot(uv * 23.0 + uTime * 0.1, vec2(269.5, 183.3)));
    float organicNoise = (noise1 + noise2) * 0.5;
    
    // Apply subtle noise variation
    color *= (0.95 + organicNoise * 0.1);
    
    // Create flowing highlight patterns
    vec2 flowUv = uv + vec2(sin(uTime * 0.3), cos(uTime * 0.4)) * 0.05;
    float flowPattern = sin(flowUv.x * 8.0 + uTime) * sin(flowUv.y * 6.0 + uTime * 1.3);
    flowPattern = flowPattern * 0.5 + 0.5;
    flowPattern = pow(flowPattern, 3.0) * 0.15;
    
    color += cellColor * flowPattern;
    
    // Distance from center for overall glow
    vec2 center = uv - 0.5;
    float centerDist = length(center);
    float centerGlow = 1.0 / (1.0 + centerDist * 2.0);
    color *= (0.8 + centerGlow * 0.3);
    
    // Vignette effect (consistent with other effects)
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

    void VoronoiBackground::renderToTexture()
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
