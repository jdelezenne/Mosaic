#include "MetaballsBackground.hpp"
#include "AmbientVisualColorUtilities.hpp"

#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/Graphics/GraphicsUtilities.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/UI/ColorConversion.hpp"
#include "Mosaic/UI/Common.hpp"
#include "Mosaic/UI/ThemeManager.hpp"

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(MetaballsBackgroundProvider)
    bool MetaballsBackground::initialize()
    {
        return true;
    }

    void MetaballsBackground::finalize()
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

    void MetaballsBackground::update(ImVec2 const& desiredSize)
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

    void MetaballsBackground::render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size)
    {
        if (glTextureId == 0)
        {
            return;
        }

        ImVec2 bottomRight = ImVec2(origin.x + size.x, origin.y + size.y);

        drawList->AddImage(
            reinterpret_cast<ImTextureID>(static_cast<uint64>(glTextureId)),
            origin,
            bottomRight);
    }

    void MetaballsBackground::ensureResources(ImVec2 const& desiredSize)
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
uniform vec3 uCoreColor;
uniform vec3 uGlowColor;
uniform float uIntensity;
uniform float uSpeed;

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

// Smooth minimum function for metaballs blending
float smin(float a, float b, float k) {
    float h = clamp(0.5 + 0.5 * (b - a) / k, 0.0, 1.0);
    return mix(b, a, h) - k * h * (1.0 - h);
}

// Distance function for a circle/sphere
float sdCircle(vec2 p, float r) {
    return length(p) - r;
}

// Metaballs field computation
float metaballsField(vec2 p, float time) {
    // Normalize coordinates to [-1, 1] range, maintaining aspect ratio
    vec2 uv = (p / uResolution) * 2.0 - 1.0;
    uv.x *= uResolution.x / uResolution.y; // Correct aspect ratio
    
    float field = 1000.0; // Start with large distance
    
    // Apply speed multiplier to time
    float animTime = time * uSpeed;
    
    // First metaball - large, slow moving
    vec2 pos1 = vec2(sin(animTime * 0.8) * 0.6, cos(animTime * 0.6) * 0.4);
    float size1 = 0.35 + sin(animTime * 1.2) * 0.15;
    float dist1 = sdCircle(uv - pos1, size1);
    field = smin(field, dist1, 0.3);
    
    // Second metaball - medium, diagonal movement
    vec2 pos2 = vec2(cos(animTime * 1.1 + 1.5) * 0.5, sin(animTime * 0.9 + 1.5) * 0.6);
    float size2 = 0.25 + cos(animTime * 1.5 + 2.0) * 0.12;
    float dist2 = sdCircle(uv - pos2, size2);
    field = smin(field, dist2, 0.35);
    
    // Third metaball - smaller, faster
    vec2 pos3 = vec2(sin(animTime * 1.6 + 3.0) * 0.7, cos(animTime * 1.3 + 3.0) * 0.5);
    float size3 = 0.2 + sin(animTime * 2.0 + 1.0) * 0.08;
    float dist3 = sdCircle(uv - pos3, size3);
    field = smin(field, dist3, 0.25);
    
    // Fourth metaball - small, erratic
    vec2 pos4 = vec2(cos(animTime * 2.1 + 4.5) * 0.4, sin(animTime * 1.8 + 4.5) * 0.7);
    float size4 = 0.15 + cos(animTime * 2.5 + 5.0) * 0.07;
    float dist4 = sdCircle(uv - pos4, size4);
    field = smin(field, dist4, 0.2);
    
    // Fifth metaball - tiny, very fast
    vec2 pos5 = vec2(sin(animTime * 2.8 + 6.0) * 0.8, cos(animTime * 2.4 + 6.0) * 0.3);
    float size5 = 0.12 + sin(animTime * 3.0 + 3.5) * 0.05;
    float dist5 = sdCircle(uv - pos5, size5);
    field = smin(field, dist5, 0.15);
    
    return field;
}

void main() {
    vec2 uv = vUV;
    vec2 pixel = uv * uResolution;
    
    // Compute metaballs field
    float field = metaballsField(pixel, uTime);
    
    // Convert distance field to alpha with intensity scaling
    float alpha = (1.0 - smoothstep(-0.05, 0.05, field)) * uIntensity;
    
    // Add some internal structure with gradients
    float innerGlow = (1.0 - smoothstep(-0.2, 0.0, field)) * uIntensity;
    float outerGlow = (1.0 - smoothstep(-0.1, 0.3, field)) * uIntensity;
    
    // Create layered coloring
    vec3 color = uBackgroundColor;
    
    // Inner core - bright custom core color
    vec3 brightCoreColor = uCoreColor * 1.3;
    color = mix(color, brightCoreColor, innerGlow * 0.8);
    
    // Outer glow - custom glow color
    vec3 softGlowColor = uGlowColor * 0.7;
    color = mix(color, softGlowColor, outerGlow * 0.5);
    
    // Main metaballs shape - blend of core and glow colors
    vec3 ballColor = mix(uCoreColor, uGlowColor, 0.3);
    color = mix(color, ballColor, alpha * 0.9);
    
    // Add subtle noise for texture
    float noisePattern = noise(uv * 12.0 + uTime * uSpeed * 0.2) * 0.05 * uIntensity;
    alpha += noisePattern;
    
    // Vignette effect (consistent with other effects)
    vec2 center = uv - 0.5;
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

    void MetaballsBackground::renderToTexture()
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

        // Get theme colors as fallbacks
        ImVec4 accentColor = Theme::Accent();
        ImVec4 backgroundColor = Theme::WindowBackground();

        // Read custom color settings
        ImVec4 coreColor = accentColor;
        ImVec4 glowColor = ImVec4(0.40f, 0.20f, 0.80f, 1.0f); // Default purple
        float intensity = 1.0f;
        float speed = 1.0f;

        using namespace UI;

        // Use Color type directly - no manual parsing needed
        coreColor = toImVec4(ExtensionSettings::get<Color>("metaballs.coreColor"));
        glowColor = toImVec4(ExtensionSettings::get<Color>("metaballs.glowColor"));

        // Read numeric settings
        intensity = ExtensionSettings::get<float>("metaballs.intensity");
        speed = ExtensionSettings::get<float>("metaballs.speed");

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
        int locCoreColor = glGetUniformLocation(glProgram, "uCoreColor");
        int locGlowColor = glGetUniformLocation(glProgram, "uGlowColor");
        int locIntensity = glGetUniformLocation(glProgram, "uIntensity");
        int locSpeed = glGetUniformLocation(glProgram, "uSpeed");

        if (locTime >= 0)
            glUniform1f(locTime, animationTime);
        if (locRes >= 0)
            glUniform2f(locRes, static_cast<float>(rtWidth), static_cast<float>(rtHeight));
        if (locAccent >= 0)
            glUniform3f(locAccent, accentColor.x, accentColor.y, accentColor.z);
        if (locBackground >= 0)
            glUniform3f(locBackground, backgroundColor.x, backgroundColor.y, backgroundColor.z);
        if (locCoreColor >= 0)
            glUniform3f(locCoreColor, coreColor.x, coreColor.y, coreColor.z);
        if (locGlowColor >= 0)
            glUniform3f(locGlowColor, glowColor.x, glowColor.y, glowColor.z);
        if (locIntensity >= 0)
            glUniform1f(locIntensity, intensity);
        if (locSpeed >= 0)
            glUniform1f(locSpeed, speed);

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
