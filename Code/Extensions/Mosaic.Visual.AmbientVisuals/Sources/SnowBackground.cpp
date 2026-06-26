#include "SnowBackground.hpp"
#include "AmbientVisualService.hpp"

#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/Graphics/GraphicsUtilities.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/UI/ThemeManager.hpp"

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(SnowBackgroundProvider)
    bool SnowBackground::initialize()
    {
        return true;
    }

    void SnowBackground::finalize()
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

        rtWidth = 0;
        rtHeight = 0;
    }

    void SnowBackground::update(ImVec2 const& desiredSize)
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

    void SnowBackground::render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size)
    {
        if (glTextureId == 0)
        {
            return;
        }

        // Draw the rendered texture using the provided drawList (respects foreground/background mode)
        ImVec2 bottomRight = ImVec2(origin.x + size.x, origin.y + size.y);

        drawList->AddImage(
            reinterpret_cast<ImTextureID>(static_cast<uint64>(glTextureId)),
            origin,
            bottomRight);
    }

    void SnowBackground::ensureResources(ImVec2 const& desiredSize)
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

// Simple hash function for pseudo-random values
float hash(float n)
{
    return fract(sin(n) * 43758.5453123);
}

// Generate a circular snowflake
float snowflake(vec2 uv, vec2 pos, float radius)
{
    vec2 pixel = uv * uResolution;
    vec2 snowPixel = pos * uResolution;
    
    // Distance from snowflake center
    float dist = distance(pixel, snowPixel);
    
    // Create circular snowflake with soft edges
    float flake = smoothstep(radius + 0.5, radius - 0.5, dist);
    
    return flake;
}

void main()
{
    vec2 uv = vUV;
    float time = uTime;
    
    // Simulate 100 snowflakes (fewer than rain for more gentle effect)
    float totalSnow = 0.0;
    
    for(int i = 0; i < 100; i++)
    {
        float id = float(i);
        
        // Generate pseudo-random properties for each snowflake
        float random1 = hash(id);
        float random2 = hash(id + 100.0);
        float random3 = hash(id + 200.0);
        float random4 = hash(id + 300.0);
        float random5 = hash(id + 400.0);
        
        // Snowflake parameters (slower and more varied than rain):
        float speed = 30.0 + random1 * 50.0;   // 30-80 pixels per second (slower than rain)
        float radius = 1.5 + random2 * 2.5;    // 1.5-4 pixel radius 
        float alpha = 0.2 + random3 * 0.4;     // 0.2-0.6 (more transparent than rain)
        float driftAmount = random4 * 0.3 - 0.15; // -0.15 to 0.15 horizontal drift
        
        // Initial X position (random across screen)
        float startX = hash(id + 500.0);
        
        // Add gentle horizontal drift (swaying motion)
        float driftOffset = sin(time * 0.5 + random5 * 6.28) * driftAmount * 50.0;
        float currentX = startX + driftOffset / uResolution.x;
        
        // Calculate Y position with time-based falling (matching rain logic)
        // Add random time offset to distribute snowflakes naturally from the start
        float timeOffset = hash(id + 600.0) * 150.0; // Random time offset (0-150 seconds, longer for slower snow)
        float adjustedTime = time + timeOffset;
        float fallDistance = speed * adjustedTime;
        float cycleLength = uResolution.y + radius * 4.0; // Full cycle length
        
        // Current Y position in the cycle
        float cyclePosY = mod(fallDistance, cycleLength);
        float currentY = cyclePosY - radius * 2.0; // Start just above screen
        
        // Keep X position within screen bounds
        currentX = fract(currentX + 1.0);
        
        // Convert to UV coordinates
        vec2 snowPos = vec2(currentX, currentY / uResolution.y);
        
        // Generate the circular snowflake
        float flake = snowflake(uv, snowPos, radius);
        totalSnow += flake * alpha;
    }
    
    // Apply snow with a lighter tint of accent color
    vec3 snowColor = mix(vec3(1.0), uAccentColor, 0.3); // Much whiter than accent
    vec3 color = mix(vec3(0.0), snowColor, clamp(totalSnow, 0.0, 1.0));

    // Calculate proper alpha based on render mode
    float alpha = clamp(totalSnow, 0.0, 1.0);
    
    FragColor = vec4(color, alpha);
})";
            glProgram = Graphics::ShaderUtilities::createProgram(kVS, kFS);
        }

        if (needRecreate)
        {
            if (glTextureId != 0)
            {
                GLuint id = glTextureId;
                glDeleteTextures(1, &id);
            }

            if (glFbo != 0)
            {
                GLuint id = glFbo;
                glDeleteFramebuffers(1, &id);
            }

            glGenTextures(1, &glTextureId);
            glBindTexture(GL_TEXTURE_2D, glTextureId);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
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

                // Full-screen triangle (more efficient than quad)
                static float const vertices[] = {-1.0f, -1.0f, 3.0f, -1.0f, -1.0f, 3.0f};
                glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
                glEnableVertexAttribArray(0);
                glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
                glBindVertexArray(0);
                glBindBuffer(GL_ARRAY_BUFFER, 0);
            }
        }
    }

    void SnowBackground::renderToTexture()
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

        // Get intensity from settings
        float intensity = ExtensionSettings::get<float>("snow.intensity");
        glUniform1f(glGetUniformLocation(glProgram, "uIntensity"), intensity);

        // Get colors from theme
        ImVec4 accentColor = Theme::Accent();
        glUniform3f(glGetUniformLocation(glProgram, "uAccentColor"), accentColor.x, accentColor.y, accentColor.z);

        // Draw fullscreen triangle
        glDrawArrays(GL_TRIANGLES, 0, 3);

        // Restore state
        glBindFramebuffer(GL_FRAMEBUFFER, prevFbo);
        glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
        glUseProgram(0);
        glBindVertexArray(0);
    }

}
