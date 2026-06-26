#include "CoffeeBackground.hpp"

#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/Graphics/GraphicsUtilities.hpp"
#include "Mosaic/UI/ImGuiFunctions.hpp"

#include <algorithm>
#include <cmath>

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(CoffeeBackgroundProvider)

    namespace
    {
        constexpr char const* vsFullscreen = R"(
            #version 330 core
            layout(location = 0) in vec2 aPos;
            layout(location = 1) in vec2 aUV;
            out vec2 vUV;
            void main()
            {
                vUV = aUV;
                gl_Position = vec4(aPos, 0.0, 1.0);
            }
        )";

        constexpr char const* fsAdvect = R"(
            #version 330 core
            in vec2 vUV;
            out vec4 FragColor;
            uniform sampler2D uSource;
            uniform sampler2D uVelocity;
            uniform float uDt;
            uniform float uDissipation;
            void main()
            {
                vec2 vel = texture(uVelocity, vUV).xy;
                vec2 coord = vUV - uDt * vel;
                FragColor = texture(uSource, coord) * uDissipation;
            }
        )";

        constexpr char const* fsDivergence = R"(
            #version 330 core
            in vec2 vUV;
            out vec4 FragColor;
            uniform sampler2D uVelocity;
            uniform vec2 uTexel;
            void main()
            {
                float L = texture(uVelocity, vUV - vec2(uTexel.x, 0.0)).x;
                float R = texture(uVelocity, vUV + vec2(uTexel.x, 0.0)).x;
                float B = texture(uVelocity, vUV - vec2(0.0, uTexel.y)).y;
                float T = texture(uVelocity, vUV + vec2(0.0, uTexel.y)).y;
                float div = 0.5 * (R - L + T - B);
                FragColor = vec4(div, 0.0, 0.0, 1.0);
            }
        )";

        constexpr char const* fsJacobi = R"(
            #version 330 core
            in vec2 vUV;
            out vec4 FragColor;
            uniform sampler2D uPressure;
            uniform sampler2D uDivergence;
            uniform vec2 uTexel;
            void main()
            {
                float L = texture(uPressure, vUV - vec2(uTexel.x, 0.0)).x;
                float R = texture(uPressure, vUV + vec2(uTexel.x, 0.0)).x;
                float B = texture(uPressure, vUV - vec2(0.0, uTexel.y)).x;
                float T = texture(uPressure, vUV + vec2(0.0, uTexel.y)).x;
                float div = texture(uDivergence, vUV).x;
                FragColor = vec4((L + R + B + T - div) * 0.25, 0.0, 0.0, 1.0);
            }
        )";

        constexpr char const* fsGradient = R"(
            #version 330 core
            in vec2 vUV;
            out vec4 FragColor;
            uniform sampler2D uVelocity;
            uniform sampler2D uPressure;
            uniform vec2 uTexel;
            void main()
            {
                float L = texture(uPressure, vUV - vec2(uTexel.x, 0.0)).x;
                float R = texture(uPressure, vUV + vec2(uTexel.x, 0.0)).x;
                float B = texture(uPressure, vUV - vec2(0.0, uTexel.y)).x;
                float T = texture(uPressure, vUV + vec2(0.0, uTexel.y)).x;
                vec2 vel = texture(uVelocity, vUV).xy - 0.5 * vec2(R - L, T - B);
                FragColor = vec4(vel, 0.0, 1.0);
            }
        )";

        constexpr char const* fsSplatDye = R"(
            #version 330 core
            in vec2 vUV;
            out vec4 FragColor;
            uniform sampler2D uTarget;
            uniform vec2 uPoint;
            uniform float uAmount;
            uniform float uRadius;
            void main()
            {
                vec2 p = vUV - uPoint;
                float w = exp(-dot(p, p) / max(uRadius, 1e-6));
                float base = texture(uTarget, vUV).r;
                FragColor = vec4(clamp(base + uAmount * w, 0.0, 1.5), 0.0, 0.0, 1.0);
            }
        )";

        constexpr char const* fsSplatVel = R"(
            #version 330 core
            in vec2 vUV;
            out vec4 FragColor;
            uniform sampler2D uTarget;
            uniform vec2 uPoint;
            uniform vec2 uValue;
            uniform float uRadius;
            void main()
            {
                vec2 p = vUV - uPoint;
                float w = exp(-dot(p, p) / max(uRadius, 1e-6));
                vec2 base = texture(uTarget, vUV).xy;
                FragColor = vec4(base + uValue * w, 0.0, 1.0);
            }
        )";

        constexpr char const* fsCurl = R"(
            #version 330 core
            in vec2 vUV;
            out vec4 FragColor;
            uniform sampler2D uVelocity;
            uniform vec2 uTexel;
            void main()
            {
                float L = texture(uVelocity, vUV - vec2(uTexel.x, 0.0)).y;
                float R = texture(uVelocity, vUV + vec2(uTexel.x, 0.0)).y;
                float B = texture(uVelocity, vUV - vec2(0.0, uTexel.y)).x;
                float T = texture(uVelocity, vUV + vec2(0.0, uTexel.y)).x;
                FragColor = vec4(0.5 * (R - L - T + B), 0.0, 0.0, 1.0);
            }
        )";

        constexpr char const* fsVorticity = R"(
            #version 330 core
            in vec2 vUV;
            out vec4 FragColor;
            uniform sampler2D uVelocity;
            uniform sampler2D uCurl;
            uniform vec2 uTexel;
            uniform float uStrength;
            uniform float uDt;
            void main()
            {
                float L = texture(uCurl, vUV - vec2(uTexel.x, 0.0)).x;
                float R = texture(uCurl, vUV + vec2(uTexel.x, 0.0)).x;
                float B = texture(uCurl, vUV - vec2(0.0, uTexel.y)).x;
                float T = texture(uCurl, vUV + vec2(0.0, uTexel.y)).x;
                float C = texture(uCurl, vUV).x;
                vec2 force = 0.5 * vec2(abs(T) - abs(B), abs(R) - abs(L));
                force /= length(force) + 1e-5;
                force *= uStrength * C;
                force.y *= -1.0;
                vec2 vel = texture(uVelocity, vUV).xy + force * uDt;
                FragColor = vec4(vel, 0.0, 1.0);
            }
        )";

        constexpr char const* fsComposite = R"(
            #version 330 core
            in vec2 vUV;
            out vec4 FragColor;
            uniform sampler2D uDye;
            uniform vec2 uCenter;
            uniform float uRadius;
            uniform float uAspect;
            uniform float uTime;
            void main()
            {
                vec2 p = vUV - uCenter;
                p.x *= uAspect;
                float r = length(p);

                float cupMask = 1.0 - smoothstep(uRadius - 0.004, uRadius + 0.002, r);
                if (cupMask <= 0.001)
                {
                    FragColor = vec4(0.0);
                    return;
                }

                float milk = clamp(texture(uDye, vUV).r, 0.0, 1.0);

                // Layered coffee / foam palette
                vec3 darkCoffee = vec3(0.14, 0.07, 0.03);
                vec3 coffee = vec3(0.30, 0.16, 0.08);
                vec3 crema = vec3(0.62, 0.42, 0.24);
                vec3 milkCol = vec3(0.96, 0.93, 0.86);
                vec3 foam = vec3(0.99, 0.97, 0.92);

                vec3 liquid = mix(darkCoffee, coffee, smoothstep(0.0, 0.35, milk));
                liquid = mix(liquid, crema, smoothstep(0.25, 0.55, milk));
                liquid = mix(liquid, milkCol, smoothstep(0.45, 0.85, milk));
                liquid = mix(liquid, foam, smoothstep(0.8, 1.0, milk));

                // Soft surface shading
                vec2 n = p / max(uRadius, 1e-5);
                float shade = 0.85 + 0.15 * n.y;
                float highlight = exp(-dot(n - vec2(-0.25, -0.35), n - vec2(-0.25, -0.35)) * 8.0) * 0.18;
                liquid = liquid * shade + vec3(highlight);

                // Gentle shimmer while idle
                float shimmer = 0.02 * sin(uTime * 1.7 + n.x * 12.0 + n.y * 9.0);
                liquid += shimmer;

                // Ceramic rim
                float rimInner = uRadius * 0.92;
                float rimOuter = uRadius * 1.01;
                float rim = smoothstep(rimInner, uRadius, r) * (1.0 - smoothstep(uRadius, rimOuter, r));
                vec3 ceramic = vec3(0.90, 0.88, 0.84);
                vec3 ceramicShade = mix(ceramic * 0.75, ceramic, 0.5 + 0.5 * n.x);
                liquid = mix(liquid, ceramicShade, rim * 0.95);

                // Inner wall shadow near rim
                float wall = smoothstep(uRadius * 0.78, uRadius * 0.92, r) * (1.0 - rim);
                liquid *= 1.0 - wall * 0.18;

                FragColor = vec4(liquid, cupMask);
            }
        )";

        void deleteTexture(unsigned int& id)
        {
            if (id != 0)
            {
                GLuint tmp = id;
                glDeleteTextures(1, &tmp);
                id = 0;
            }
        }

        void deleteFramebuffer(unsigned int& id)
        {
            if (id != 0)
            {
                GLuint tmp = id;
                glDeleteFramebuffers(1, &tmp);
                id = 0;
            }
        }

        void deleteProgram(unsigned int& id)
        {
            if (id != 0)
            {
                glDeleteProgram(id);
                id = 0;
            }
        }

        void deleteBuffer(unsigned int& id)
        {
            if (id != 0)
            {
                GLuint tmp = id;
                glDeleteBuffers(1, &tmp);
                id = 0;
            }
        }

        void deleteVertexArray(unsigned int& id)
        {
            if (id != 0)
            {
                GLuint tmp = id;
                glDeleteVertexArrays(1, &tmp);
                id = 0;
            }
        }
    }

    bool CoffeeBackground::initialize()
    {
        return true;
    }

    void CoffeeBackground::finalize()
    {
        destroyResources();
    }

    void CoffeeBackground::destroyFluidResources()
    {
        deleteTexture(texVelocityA);
        deleteTexture(texVelocityB);
        deleteTexture(texDyeA);
        deleteTexture(texDyeB);
        deleteTexture(texPressureA);
        deleteTexture(texPressureB);
        deleteTexture(texDivergence);
        deleteTexture(texCurl);
        deleteFramebuffer(fboSim);

        deleteProgram(progAdvect);
        deleteProgram(progDivergence);
        deleteProgram(progJacobi);
        deleteProgram(progGradient);
        deleteProgram(progSplatDye);
        deleteProgram(progSplatVel);
        deleteProgram(progCurl);
        deleteProgram(progVorticity);
        deleteProgram(progComposite);

        simWidth = 0;
        simHeight = 0;
    }

    void CoffeeBackground::destroyResources()
    {
        destroyFluidResources();
        deleteTexture(glTextureId);
        deleteFramebuffer(glFbo);
        deleteVertexArray(glVao);
        deleteBuffer(glVbo);
        rtWidth = 0;
        rtHeight = 0;
    }

    void CoffeeBackground::update(ImVec2 const& desiredSize)
    {
        // Keep size available for hit-testing before render() runs
        if (desiredSize.x > 0.0f && desiredSize.y > 0.0f)
        {
            renderSize = desiredSize;
        }

        ensureResources(desiredSize);

        double const now = ImGui::GetTime();
        if (lastUpdateTime == 0.0)
        {
            lastUpdateTime = now;
            return;
        }

        float dt = std::clamp(static_cast<float>(now - lastUpdateTime), 0.0f, 0.05f);
        lastUpdateTime = now;
        timeSeconds += dt;

        swirlSpeed = ExtensionSettings::get<float>("coffee.swirlSpeed");
        pourStrength = ExtensionSettings::get<float>("coffee.pourStrength");
        stirStrength = ExtensionSettings::get<float>("coffee.stirStrength");
        dyeDissipation = ExtensionSettings::get<float>("coffee.dyeDissipation");
        velDissipation = ExtensionSettings::get<float>("coffee.velocityDissipation");
        pressureIterations = ExtensionSettings::get<int>("coffee.pressureIterations");

        handleInput();
        stepFluid(dt);
    }

    void CoffeeBackground::render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size)
    {
        renderOrigin = origin;
        renderSize = size;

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
            ImVec2(1, 0));
    }

    ImVec2 CoffeeBackground::screenToUv(ImVec2 const& screen) const
    {
        if (renderSize.x <= 0.0f || renderSize.y <= 0.0f)
        {
            return ImVec2(-1.0f, -1.0f);
        }

        // Image is drawn with flipped V so GL +Y matches screen up; invert mouse Y to match.
        return ImVec2(
            (screen.x - renderOrigin.x) / renderSize.x,
            1.0f - ((screen.y - renderOrigin.y) / renderSize.y));
    }

    bool CoffeeBackground::isInsideCup(ImVec2 const& uv) const
    {
        if (uv.x < 0.0f || uv.x > 1.0f || uv.y < 0.0f || uv.y > 1.0f)
        {
            return false;
        }

        float aspect = (renderSize.y > 0.0f) ? (renderSize.x / renderSize.y) : 1.0f;
        ImVec2 p(uv.x - cupCenter.x, uv.y - cupCenter.y);
        p.x *= aspect;
        return (p.x * p.x + p.y * p.y) <= (cupRadius * cupRadius);
    }

    void CoffeeBackground::handleInput()
    {
        bool const uiCapturesMouse = ImGui::GetIO().WantCaptureMouse;
        ImVec2 const mouse = ImGui::getMousePos();
        ImVec2 const uv = screenToUv(mouse);
        bool const inside = isInsideCup(uv);

        // Double-click resets the cup to black coffee
        if (!uiCapturesMouse && inside && ImGui::isMouseDoubleClicked(ImGui::MouseButton::Left))
        {
            clearTexture(texDyeA, 0.0f, 0.0f, 0.0f, 1.0f);
            clearTexture(texVelocityA, 0.0f, 0.0f, 0.0f, 1.0f);
            clearTexture(texPressureA, 0.0f, 0.0f, 0.0f, 1.0f);
            hasLastMouse = false;
            wasPouring = false;
            return;
        }

        bool const pouring = !uiCapturesMouse && inside && ImGui::isMouseDown(ImGui::MouseButton::Left);
        if (pouring)
        {
            float dyeRadius = 0.006f;
            float velRadius = 0.014f;
            splatDye(uv, 0.08f * pourStrength, dyeRadius);

            if (hasLastMouse && wasPouring)
            {
                ImVec2 delta(uv.x - lastMouseUv.x, uv.y - lastMouseUv.y);
                float speed = std::sqrt(delta.x * delta.x + delta.y * delta.y);
                if (speed > 1e-5f)
                {
                    float force = stirStrength * 1.2f;
                    splatVelocity(uv, ImVec2(delta.x * force, delta.y * force), velRadius);
                }
            }

            lastMouseUv = uv;
            hasLastMouse = true;
            wasPouring = true;
        }
        else
        {
            hasLastMouse = false;
            wasPouring = false;
        }
    }

    void CoffeeBackground::ensureResources(ImVec2 const& desiredSize)
    {
        int width = std::max(8, static_cast<int>(desiredSize.x));
        int height = std::max(8, static_cast<int>(desiredSize.y));

        bool const needsInit = (glVao == 0);
        bool const needsResize = (rtWidth != width || rtHeight != height);

        if (needsInit)
        {
            glGenVertexArrays(1, &glVao);
            glGenBuffers(1, &glVbo);

            float vertices[] = {
                -1.0f, -1.0f, 0.0f, 0.0f,
                1.0f, -1.0f, 1.0f, 0.0f,
                1.0f, 1.0f, 1.0f, 1.0f,
                -1.0f, 1.0f, 0.0f, 1.0f,
            };

            glBindVertexArray(glVao);
            glBindBuffer(GL_ARRAY_BUFFER, glVbo);
            glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
            glEnableVertexAttribArray(0);
            glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), reinterpret_cast<void*>(0));
            glEnableVertexAttribArray(1);
            glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), reinterpret_cast<void*>(2 * sizeof(float)));
            glBindVertexArray(0);
        }

        if (needsResize)
        {
            deleteTexture(glTextureId);
            deleteFramebuffer(glFbo);

            glGenTextures(1, &glTextureId);
            glBindTexture(GL_TEXTURE_2D, glTextureId);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);

            glGenFramebuffers(1, &glFbo);
            glBindFramebuffer(GL_FRAMEBUFFER, glFbo);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, glTextureId, 0);
            if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            {
                MOSAIC_LOG_ERROR("CoffeeBackground", "Output framebuffer incomplete");
            }
            glBindFramebuffer(GL_FRAMEBUFFER, 0);

            rtWidth = width;
            rtHeight = height;
            ensureFluidResources(width, height);
        }
    }

    void CoffeeBackground::ensureFluidResources(int width, int height)
    {
        int w = std::max(32, width / 2);
        int h = std::max(32, height / 2);
        if (w == simWidth && h == simHeight && texVelocityA != 0)
        {
            return;
        }

        simWidth = w;
        simHeight = h;

        auto createTex = [&](unsigned int& id)
        {
            deleteTexture(id);
            glGenTextures(1, &id);
            glBindTexture(GL_TEXTURE_2D, id);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, simWidth, simHeight, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
        };

        createTex(texVelocityA);
        createTex(texVelocityB);
        createTex(texDyeA);
        createTex(texDyeB);
        createTex(texPressureA);
        createTex(texPressureB);
        createTex(texDivergence);
        createTex(texCurl);

        if (fboSim == 0)
        {
            glGenFramebuffers(1, &fboSim);
        }

        if (progAdvect == 0)
            progAdvect = Graphics::ShaderUtilities::createProgram(vsFullscreen, fsAdvect);
        if (progDivergence == 0)
            progDivergence = Graphics::ShaderUtilities::createProgram(vsFullscreen, fsDivergence);
        if (progJacobi == 0)
            progJacobi = Graphics::ShaderUtilities::createProgram(vsFullscreen, fsJacobi);
        if (progGradient == 0)
            progGradient = Graphics::ShaderUtilities::createProgram(vsFullscreen, fsGradient);
        if (progSplatDye == 0)
            progSplatDye = Graphics::ShaderUtilities::createProgram(vsFullscreen, fsSplatDye);
        if (progSplatVel == 0)
            progSplatVel = Graphics::ShaderUtilities::createProgram(vsFullscreen, fsSplatVel);
        if (progCurl == 0)
            progCurl = Graphics::ShaderUtilities::createProgram(vsFullscreen, fsCurl);
        if (progVorticity == 0)
            progVorticity = Graphics::ShaderUtilities::createProgram(vsFullscreen, fsVorticity);
        if (progComposite == 0)
            progComposite = Graphics::ShaderUtilities::createProgram(vsFullscreen, fsComposite);

        clearTexture(texVelocityA, 0.0f, 0.0f, 0.0f, 1.0f);
        clearTexture(texDyeA, 0.0f, 0.0f, 0.0f, 1.0f);
        clearTexture(texPressureA, 0.0f, 0.0f, 0.0f, 1.0f);
        clearTexture(texDivergence, 0.0f, 0.0f, 0.0f, 1.0f);
        clearTexture(texCurl, 0.0f, 0.0f, 0.0f, 1.0f);

        // Seed a little foam so the cup isn't a flat brown disk on first frame
        splatDye(ImVec2(cupCenter.x, cupCenter.y - cupRadius * 0.15f), 0.2f, 0.025f);
        splatVelocity(cupCenter, ImVec2(0.08f, 0.0f), 0.04f);
    }

    void CoffeeBackground::clearTexture(unsigned int texture, float r, float g, float b, float a)
    {
        if (fboSim == 0 || texture == 0)
        {
            return;
        }

        GLint prevFbo = 0;
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFbo);
        glBindFramebuffer(GL_FRAMEBUFFER, fboSim);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
        glClearColor(r, g, b, a);
        glClear(GL_COLOR_BUFFER_BIT);
        glBindFramebuffer(GL_FRAMEBUFFER, prevFbo);
    }

    void CoffeeBackground::drawFullscreen()
    {
        glBindVertexArray(glVao);
        glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
    }

    void CoffeeBackground::splatDye(ImVec2 const& point, float amount, float radius)
    {
        if (progSplatDye == 0 || fboSim == 0)
        {
            return;
        }

        GLint prevFbo = 0;
        GLint viewport[4];
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFbo);
        glGetIntegerv(GL_VIEWPORT, viewport);

        glBindFramebuffer(GL_FRAMEBUFFER, fboSim);
        glViewport(0, 0, simWidth, simHeight);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texDyeB, 0);
        glUseProgram(progSplatDye);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texDyeA);
        glUniform1i(glGetUniformLocation(progSplatDye, "uTarget"), 0);
        glUniform2f(glGetUniformLocation(progSplatDye, "uPoint"), point.x, point.y);
        glUniform1f(glGetUniformLocation(progSplatDye, "uAmount"), amount);
        glUniform1f(glGetUniformLocation(progSplatDye, "uRadius"), radius);
        drawFullscreen();
        std::swap(texDyeA, texDyeB);

        glBindFramebuffer(GL_FRAMEBUFFER, prevFbo);
        glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
        glUseProgram(0);
    }

    void CoffeeBackground::splatVelocity(ImVec2 const& point, ImVec2 const& value, float radius)
    {
        if (progSplatVel == 0 || fboSim == 0)
        {
            return;
        }

        GLint prevFbo = 0;
        GLint viewport[4];
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFbo);
        glGetIntegerv(GL_VIEWPORT, viewport);

        glBindFramebuffer(GL_FRAMEBUFFER, fboSim);
        glViewport(0, 0, simWidth, simHeight);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texVelocityB, 0);
        glUseProgram(progSplatVel);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texVelocityA);
        glUniform1i(glGetUniformLocation(progSplatVel, "uTarget"), 0);
        glUniform2f(glGetUniformLocation(progSplatVel, "uPoint"), point.x, point.y);
        glUniform2f(glGetUniformLocation(progSplatVel, "uValue"), value.x, value.y);
        glUniform1f(glGetUniformLocation(progSplatVel, "uRadius"), radius);
        drawFullscreen();
        std::swap(texVelocityA, texVelocityB);

        glBindFramebuffer(GL_FRAMEBUFFER, prevFbo);
        glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
        glUseProgram(0);
    }

    void CoffeeBackground::stepFluid(float dt)
    {
        if (simWidth <= 0 || simHeight <= 0 || fboSim == 0)
        {
            return;
        }

        GLint prevFbo = 0;
        GLint viewport[4];
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFbo);
        glGetIntegerv(GL_VIEWPORT, viewport);

        glBindFramebuffer(GL_FRAMEBUFFER, fboSim);
        glViewport(0, 0, simWidth, simHeight);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_BLEND);
        glDisable(GL_CULL_FACE);

        ImVec2 texel(1.0f / static_cast<float>(simWidth), 1.0f / static_cast<float>(simHeight));

        // Idle swirl so the cup stays alive without input
        if (!wasPouring)
        {
            float angle = timeSeconds * swirlSpeed;
            ImVec2 tip(
                cupCenter.x + std::cos(angle) * cupRadius * 0.35f,
                cupCenter.y + std::sin(angle) * cupRadius * 0.35f);
            ImVec2 tangent(-std::sin(angle), std::cos(angle));
            splatVelocity(tip, ImVec2(tangent.x * 0.05f * swirlSpeed, tangent.y * 0.05f * swirlSpeed), 0.025f);

            // Occasional soft milk drip
            if (std::fmod(timeSeconds, 4.5f) < dt * 2.0f)
            {
                splatDye(ImVec2(cupCenter.x, cupCenter.y - cupRadius * 0.55f), 0.06f * pourStrength, 0.006f);
            }
        }

        auto advect = [&](unsigned int& srcA, unsigned int& srcB, unsigned int velocity, float dissipation)
        {
            glUseProgram(progAdvect);
            glUniform1f(glGetUniformLocation(progAdvect, "uDt"), dt);
            glUniform1f(glGetUniformLocation(progAdvect, "uDissipation"), dissipation);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, srcA);
            glUniform1i(glGetUniformLocation(progAdvect, "uSource"), 0);
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, velocity);
            glUniform1i(glGetUniformLocation(progAdvect, "uVelocity"), 1);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, srcB, 0);
            drawFullscreen();
            std::swap(srcA, srcB);
        };

        advect(texVelocityA, texVelocityB, texVelocityA, velDissipation);

        // Curl + vorticity confinement
        glUseProgram(progCurl);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texVelocityA);
        glUniform1i(glGetUniformLocation(progCurl, "uVelocity"), 0);
        glUniform2f(glGetUniformLocation(progCurl, "uTexel"), texel.x, texel.y);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texCurl, 0);
        drawFullscreen();

        glUseProgram(progVorticity);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texVelocityA);
        glUniform1i(glGetUniformLocation(progVorticity, "uVelocity"), 0);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, texCurl);
        glUniform1i(glGetUniformLocation(progVorticity, "uCurl"), 1);
        glUniform2f(glGetUniformLocation(progVorticity, "uTexel"), texel.x, texel.y);
        glUniform1f(glGetUniformLocation(progVorticity, "uStrength"), vorticityStrength);
        glUniform1f(glGetUniformLocation(progVorticity, "uDt"), dt);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texVelocityB, 0);
        drawFullscreen();
        std::swap(texVelocityA, texVelocityB);

        // Divergence
        glUseProgram(progDivergence);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texVelocityA);
        glUniform1i(glGetUniformLocation(progDivergence, "uVelocity"), 0);
        glUniform2f(glGetUniformLocation(progDivergence, "uTexel"), texel.x, texel.y);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texDivergence, 0);
        drawFullscreen();

        // Pressure solve
        clearTexture(texPressureA, 0.0f, 0.0f, 0.0f, 1.0f);
        glBindFramebuffer(GL_FRAMEBUFFER, fboSim);
        glViewport(0, 0, simWidth, simHeight);
        glUseProgram(progJacobi);
        glUniform2f(glGetUniformLocation(progJacobi, "uTexel"), texel.x, texel.y);
        for (int i = 0; i < pressureIterations; ++i)
        {
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, texPressureA);
            glUniform1i(glGetUniformLocation(progJacobi, "uPressure"), 0);
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, texDivergence);
            glUniform1i(glGetUniformLocation(progJacobi, "uDivergence"), 1);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texPressureB, 0);
            drawFullscreen();
            std::swap(texPressureA, texPressureB);
        }

        // Subtract pressure gradient
        glUseProgram(progGradient);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texVelocityA);
        glUniform1i(glGetUniformLocation(progGradient, "uVelocity"), 0);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, texPressureA);
        glUniform1i(glGetUniformLocation(progGradient, "uPressure"), 1);
        glUniform2f(glGetUniformLocation(progGradient, "uTexel"), texel.x, texel.y);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texVelocityB, 0);
        drawFullscreen();
        std::swap(texVelocityA, texVelocityB);

        // Advect dye
        advect(texDyeA, texDyeB, texVelocityA, dyeDissipation);

        glBindFramebuffer(GL_FRAMEBUFFER, prevFbo);
        glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
        glUseProgram(0);
    }

    void CoffeeBackground::renderToTexture()
    {
        if (glFbo == 0 || progComposite == 0)
        {
            return;
        }

        GLint prevFbo = 0;
        GLint viewport[4];
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFbo);
        glGetIntegerv(GL_VIEWPORT, viewport);

        glBindFramebuffer(GL_FRAMEBUFFER, glFbo);
        glViewport(0, 0, rtWidth, rtHeight);
        glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        glUseProgram(progComposite);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texDyeA);
        glUniform1i(glGetUniformLocation(progComposite, "uDye"), 0);
        glUniform2f(glGetUniformLocation(progComposite, "uCenter"), cupCenter.x, cupCenter.y);
        glUniform1f(glGetUniformLocation(progComposite, "uRadius"), cupRadius);
        float aspect = (rtHeight > 0) ? (static_cast<float>(rtWidth) / static_cast<float>(rtHeight)) : 1.0f;
        glUniform1f(glGetUniformLocation(progComposite, "uAspect"), aspect);
        glUniform1f(glGetUniformLocation(progComposite, "uTime"), timeSeconds);
        drawFullscreen();

        glDisable(GL_BLEND);
        glBindFramebuffer(GL_FRAMEBUFFER, prevFbo);
        glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
        glUseProgram(0);
    }
}
