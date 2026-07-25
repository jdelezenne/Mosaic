#include "WarpTunnelBackground.hpp"

#include "Mosaic/Core/Color.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/Graphics/GraphicsUtilities.hpp"
#include "Mosaic/UI/ColorConversion.hpp"
#include "Mosaic/UI/Common.hpp"

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(WarpTunnelBackgroundProvider)
    bool WarpTunnelBackground::initialize()
    {
        return true;
    }

    void WarpTunnelBackground::finalize()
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

    void WarpTunnelBackground::update([[maybe_unused]] ImVec2 const& desiredSize)
    {
        double const now = ImGui::GetTime();
        if (lastUpdateTime == 0.0)
        {
            lastUpdateTime = now;
        }
        float const dt = static_cast<float>(now - lastUpdateTime);
        lastUpdateTime = now;
        animationTime += dt;
    }

    void WarpTunnelBackground::ensureResources(ImVec2 const& desiredSize)
    {
        int const w = std::max(8, static_cast<int>(desiredSize.x));
        int const h = std::max(8, static_cast<int>(desiredSize.y));

        bool needRecreate = (w != rtWidth) || (h != rtHeight) || glTextureId == 0 || glFbo == 0;

        if (glProgram == 0)
        {
            // OpenGL 3.2 core compatible vertex shader
            static char const* kVS = R"(#version 150
            in vec2 position;
            out vec2 fragCoord;
            void main() {
                fragCoord = position * 0.5 + 0.5;
                gl_Position = vec4(position, 0.0, 1.0);
            })";

            // Fragment shader adapted from the provided warp tunnel effect
            static char const* kFS = R"(#version 150
            in vec2 fragCoord;
            out vec4 fragColor;
            
            uniform float iTime;
            uniform vec2 iResolution;
            uniform vec3 uPrimaryColor;
            uniform vec3 uSecondaryColor;
            uniform float uSpeed;
            uniform float uDirection;
            uniform float uIntensity;
            
            #define PI 3.14159265359
            
            void mainImage( out vec4 color, in vec2 coord )
            {
                vec2 uv = coord.xy / iResolution.xy / .5 - 1.;
                uv.x *= iResolution.x / iResolution.y;
                
                // make a tube
                float f = 1. / length(uv);
                
                // add the angle
                f += atan(uv.x, uv.y) / acos(0.);
                
                // let's roll with speed and direction control
                f += iTime * uSpeed * uDirection;
                
                // make it with custom intensity
                f = 1. - clamp(sin(f * PI * 2.) * dot(uv, uv) * iResolution.y / uIntensity + .5, 0., 1.);
                
                // add the darkness to the end of the tunnel
                f *= sin(length(uv) - .1);
                
                // Apply colors instead of black and white
                vec3 finalColor = mix(uSecondaryColor, uPrimaryColor, f);
                
                color = vec4(finalColor, 1.0);
            }
            
            void main() {
                mainImage(fragColor, fragCoord * iResolution);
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

            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glBindTexture(GL_TEXTURE_2D, 0);
        }
    }

    void WarpTunnelBackground::renderToTexture()
    {
        if (glProgram == 0 || glFbo == 0 || rtWidth <= 0 || rtHeight <= 0)
            return;

        // Save current OpenGL state
        GLint oldFbo, oldViewport[4];
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &oldFbo);
        glGetIntegerv(GL_VIEWPORT, oldViewport);

        // Render to our texture
        glBindFramebuffer(GL_FRAMEBUFFER, glFbo);
        glViewport(0, 0, rtWidth, rtHeight);
        glClear(GL_COLOR_BUFFER_BIT);

        glUseProgram(glProgram);

        // Read settings using Color type (defaults from extension.json)
        ImVec4 primaryColor = UI::toImVec4(ExtensionSettings::get<Color>("warptunnel.primaryColor"));
        ImVec4 secondaryColor = UI::toImVec4(ExtensionSettings::get<Color>("warptunnel.secondaryColor"));

        float speed = ExtensionSettings::get<float>("warptunnel.speed");

        // Helper function to parse direction from string
        auto parseDirection = [](String const& dirStr) -> Direction
        {
            return (dirStr == "backward") ? Direction::Backward : Direction::Forward;
        };
        Direction direction = parseDirection(ExtensionSettings::get<String>("warptunnel.direction"));

        float intensity = ExtensionSettings::get<float>("warptunnel.intensity");

        float directionMultiplier = (direction == Direction::Backward) ? -1.0f : 1.0f;

        // Set uniforms
        glUniform1f(glGetUniformLocation(glProgram, "iTime"), animationTime);
        glUniform2f(glGetUniformLocation(glProgram, "iResolution"), static_cast<float>(rtWidth), static_cast<float>(rtHeight));
        glUniform3f(glGetUniformLocation(glProgram, "uPrimaryColor"), primaryColor.x, primaryColor.y, primaryColor.z);
        glUniform3f(glGetUniformLocation(glProgram, "uSecondaryColor"), secondaryColor.x, secondaryColor.y, secondaryColor.z);
        glUniform1f(glGetUniformLocation(glProgram, "uSpeed"), speed);
        glUniform1f(glGetUniformLocation(glProgram, "uDirection"), directionMultiplier);
        glUniform1f(glGetUniformLocation(glProgram, "uIntensity"), intensity);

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

    void WarpTunnelBackground::render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size)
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
