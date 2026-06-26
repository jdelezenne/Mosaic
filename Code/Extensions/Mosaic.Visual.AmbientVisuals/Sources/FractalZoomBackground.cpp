#include "FractalZoomBackground.hpp"

#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/MathUtilities.hpp"

#include <algorithm>

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(FractalZoomBackgroundProvider)
    // Interesting zoom points for fractal exploration
    Vector<FractalZoomBackground::ZoomPoint> FractalZoomBackground::interestingPoints = {
        {-0.74529, 0.11307, 4.0, FractalType::Mandelbrot, "Seahorse Valley"},
        {-0.16, 1.0407, 8.0, FractalType::Mandelbrot, "Lightning"},
        {-1.25066, 0.02012, 10.0, FractalType::Mandelbrot, "Mini Mandelbrot"},
        {-0.7269, 0.1889, 3.0, FractalType::Julia, "Julia Dragon"},
        {-0.4, 0.6, 3.0, FractalType::Julia, "Julia Spiral"},
        {0.285, 0.01, 3.0, FractalType::Julia, "Julia Dendrite"},
        {-0.8, 0.156, 3.0, FractalType::Julia, "Julia Rabbit"},
        {-1.771, 0.0, 2.0, FractalType::BurningShip, "Burning Ship"},
        {-0.5, 0.0, 2.0, FractalType::Tricorn, "Tricorn"},
    };

    // Shader sources
    char const* FractalZoomBackground::vertexShaderSource = R"(
        #version 330 core
        layout (location = 0) in vec3 aPos;
        layout (location = 1) in vec2 aTexCoord;
        
        out vec2 TexCoord;
        
        void main()
        {
            gl_Position = vec4(aPos, 1.0);
            TexCoord = aTexCoord;
        }
    )";

    char const* FractalZoomBackground::fragmentShaderSource = R"(
        #version 330 core
        out vec4 FragColor;
        
        in vec2 TexCoord;
        
        uniform float u_time;
        uniform vec2 u_resolution;
        uniform vec2 u_center;
        uniform float u_zoom;
        uniform int u_maxIterations;
        uniform int u_fractalType;
        uniform vec2 u_juliaC;
        uniform bool u_smoothColoring;
        
        vec3 palette(float t, float time) {
            vec3 a = vec3(0.5, 0.5, 0.5);
            vec3 b = vec3(0.5, 0.5, 0.5);
            vec3 c = vec3(1.0, 1.0, 1.0);
            vec3 d = vec3(0.263, 0.416, 0.557) + sin(time * 0.5) * 0.2;
            
            return a + b*cos(6.28318*(c*t+d+time*0.1));
        }
        
        float mandelbrot(vec2 c) {
            vec2 z = vec2(0.0);
            float iterations = 0.0;
            
            for(int i = 0; i < u_maxIterations; i++) {
                if(dot(z, z) > 4.0) break;
                z = vec2(z.x*z.x - z.y*z.y, 2.0*z.x*z.y) + c;
                iterations += 1.0;
            }
            
            if(u_smoothColoring && iterations < float(u_maxIterations)) {
                iterations += 1.0 - log2(log2(dot(z, z)));
            }
            
            return iterations;
        }
        
        float julia(vec2 z) {
            float iterations = 0.0;
            
            for(int i = 0; i < u_maxIterations; i++) {
                if(dot(z, z) > 4.0) break;
                z = vec2(z.x*z.x - z.y*z.y, 2.0*z.x*z.y) + u_juliaC;
                iterations += 1.0;
            }
            
            if(u_smoothColoring && iterations < float(u_maxIterations)) {
                iterations += 1.0 - log2(log2(dot(z, z)));
            }
            
            return iterations;
        }
        
        float burningShip(vec2 c) {
            vec2 z = vec2(0.0);
            float iterations = 0.0;
            
            for(int i = 0; i < u_maxIterations; i++) {
                if(dot(z, z) > 4.0) break;
                z = vec2(z.x*z.x - z.y*z.y, 2.0*abs(z.x)*abs(z.y)) + c;
                iterations += 1.0;
            }
            
            if(u_smoothColoring && iterations < float(u_maxIterations)) {
                iterations += 1.0 - log2(log2(dot(z, z)));
            }
            
            return iterations;
        }
        
        float tricorn(vec2 c) {
            vec2 z = vec2(0.0);
            float iterations = 0.0;
            
            for(int i = 0; i < u_maxIterations; i++) {
                if(dot(z, z) > 4.0) break;
                // Conjugate of z
                z = vec2(z.x*z.x - z.y*z.y, -2.0*z.x*z.y) + c;
                iterations += 1.0;
            }
            
            if(u_smoothColoring && iterations < float(u_maxIterations)) {
                iterations += 1.0 - log2(log2(dot(z, z)));
            }
            
            return iterations;
        }
        
        void main() {
            vec2 uv = TexCoord;
            vec2 coord = (uv - 0.5) * 2.0;
            coord.x *= u_resolution.x / u_resolution.y;
            coord = coord / u_zoom + u_center;
            
            float iterations;
            if(u_fractalType == 0) {
                iterations = mandelbrot(coord);
            } else if(u_fractalType == 1) {
                iterations = julia(coord);
            } else if(u_fractalType == 2) {
                iterations = burningShip(coord);
            } else {
                iterations = tricorn(coord);
            }
            
            // Better color mapping - no pure black centers
            float t = iterations / float(u_maxIterations);
            if(iterations >= float(u_maxIterations)) {
                // Inside set - use dark colors instead of pure black
                vec3 color = palette(0.8 + 0.2 * sin(u_time), u_time) * 0.1;
                FragColor = vec4(color, 1.0);
            } else {
                // Outside set - normal coloring with enhanced contrast
                t = 1.0 - pow(1.0 - t, 0.5); // Enhance contrast
                vec3 color = palette(t * 3.0 + u_time * 0.2, u_time);
                FragColor = vec4(color, 1.0);
            }
        }
    )";

    bool FractalZoomBackground::initialize()
    {
        currentZoom = settings.initialZoom;
        targetCenterX = settings.centerX;
        targetCenterY = settings.centerY;

        // Start at first interesting point immediately
        if (!interestingPoints.isEmpty())
        {
            ZoomPoint const& point = interestingPoints[0];
            settings.centerX = point.x;
            settings.centerY = point.y;
            targetCenterX = point.x;
            targetCenterY = point.y;
            settings.fractalType = point.type;
            currentZoom = 2.0;
        }

        return true;
    }

    void FractalZoomBackground::finalize()
    {
        destroyResources();
        fractalData.removeAll();
    }

    void FractalZoomBackground::update(ImVec2 const& desiredSize)
    {
        double currentTime = ImGui::GetTime();
        float deltaTime = static_cast<float>(currentTime - lastUpdateTime);
        lastUpdateTime = currentTime;

        animationTime += deltaTime;

        // Auto-switch fractals
        if (settings.autoSwitchFractals && animationTime - lastSwitchTime >= settings.switchInterval)
        {
            switchToNextZoomPoint();
            lastSwitchTime = animationTime;
        }

        // Update zoom and center
        updateZoomTarget();

        // Update zoom level
        currentZoom *= (1.0 + settings.zoomSpeed * deltaTime);
        settings.zoomDepth = static_cast<float>(currentZoom);

        // Resize if needed
        if (currentSize.x != desiredSize.x || currentSize.y != desiredSize.y)
        {
            currentSize = desiredSize;

            // Calculate optimal render resolution
            float aspect = desiredSize.x / desiredSize.y;
            settings.renderWidth = std::min(300, static_cast<int>(desiredSize.x * 0.5f));
            settings.renderHeight = static_cast<int>(settings.renderWidth / aspect);

            fractalData.resize(settings.renderWidth * settings.renderHeight);
        }

        ensureResources(desiredSize);
    }

    void FractalZoomBackground::render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size)
    {
        if (glProgram != 0)
        {
            renderToTexture();

            if (glTextureId != 0)
            {
                drawList->AddImage(static_cast<ImTextureID>(glTextureId),
                                   origin,
                                   ImVec2(origin.x + size.x, origin.y + size.y));
            }
        }
        else
        {
            // Fallback to CPU rendering if shaders are not available
            computeFractalCPU();

            // Draw pixel by pixel (this would be slow, but serves as fallback)
            float pixelWidth = size.x / settings.renderWidth;
            float pixelHeight = size.y / settings.renderHeight;

            for (int y = 0; y < settings.renderHeight; ++y)
            {
                for (int x = 0; x < settings.renderWidth; ++x)
                {
                    float iterations = fractalData[y * settings.renderWidth + x];
                    ImU32 color = getIterationColor(static_cast<int>(iterations), iterations - static_cast<int>(iterations), animationTime);

                    if (iterations < settings.maxIterations)
                    {
                        ImVec2 p1(origin.x + x * pixelWidth, origin.y + y * pixelHeight);
                        ImVec2 p2(p1.x + pixelWidth, p1.y + pixelHeight);
                        drawList->AddRectFilled(p1, p2, color);
                    }
                }
            }
        }
    }

    void FractalZoomBackground::ensureResources(ImVec2 const& desiredSize)
    {
        int newWidth = static_cast<int>(desiredSize.x);
        int newHeight = static_cast<int>(desiredSize.y);

        if (rtWidth == newWidth && rtHeight == newHeight && glProgram != 0)
        {
            return;
        }

        destroyResources();

        rtWidth = newWidth;
        rtHeight = newHeight;

        // Create shader program
        glProgram = createShaderProgram();
        if (glProgram == 0)
        {
            MOSAIC_LOG_ERROR("FractalZoomBackground", "Failed to create shader program");
            return;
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

        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        {
            MOSAIC_LOG_ERROR("FractalZoomBackground", "Framebuffer not complete");
            destroyResources();
            return;
        }

        glBindFramebuffer(GL_FRAMEBUFFER, 0);

        // Create quad
        float vertices[] = {
            -1.0f, -1.0f, 0.0f, 0.0f, 0.0f, 1.0f, -1.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f, 1.0f, -1.0f, 1.0f, 0.0f, 0.0f, 1.0f};

        unsigned int indices[] = {0, 1, 2, 2, 3, 0};

        glGenVertexArrays(1, &glVao);
        glGenBuffers(1, &glVbo);
        unsigned int ebo;
        glGenBuffers(1, &ebo);

        glBindVertexArray(glVao);
        glBindBuffer(GL_ARRAY_BUFFER, glVbo);
        glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);

        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), static_cast<void*>(0));
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), reinterpret_cast<void*>(3 * sizeof(float)));
        glEnableVertexAttribArray(1);

        glBindVertexArray(0);
    }

    void FractalZoomBackground::renderToTexture()
    {
        if (glProgram == 0 || glFbo == 0)
        {
            return;
        }

        glBindFramebuffer(GL_FRAMEBUFFER, glFbo);
        glViewport(0, 0, rtWidth, rtHeight);
        glClear(GL_COLOR_BUFFER_BIT);

        glUseProgram(glProgram);

        // Set uniforms
        glUniform1f(glGetUniformLocation(glProgram, "u_time"), animationTime);
        glUniform2f(glGetUniformLocation(glProgram, "u_resolution"), static_cast<float>(rtWidth), static_cast<float>(rtHeight));
        glUniform2f(glGetUniformLocation(glProgram, "u_center"), static_cast<float>(settings.centerX), static_cast<float>(settings.centerY));
        glUniform1f(glGetUniformLocation(glProgram, "u_zoom"), static_cast<float>(currentZoom));
        glUniform1i(glGetUniformLocation(glProgram, "u_maxIterations"), settings.maxIterations);
        glUniform1i(glGetUniformLocation(glProgram, "u_fractalType"), static_cast<int>(settings.fractalType));
        glUniform2f(glGetUniformLocation(glProgram, "u_juliaC"), static_cast<float>(settings.juliaC_real), static_cast<float>(settings.juliaC_imag));
        glUniform1i(glGetUniformLocation(glProgram, "u_smoothColoring"), settings.smoothColoring ? 1 : 0);

        glBindVertexArray(glVao);
        glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);
        glBindVertexArray(0);

        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    void FractalZoomBackground::computeFractalCPU()
    {
        double aspect = static_cast<double>(settings.renderWidth) / settings.renderHeight;
        double zoom = currentZoom;

        for (int y = 0; y < settings.renderHeight; ++y)
        {
            for (int x = 0; x < settings.renderWidth; ++x)
            {
                double coordX = (static_cast<double>(x) / settings.renderWidth - 0.5) * 2.0 * aspect;
                double coordY = (static_cast<double>(y) / settings.renderHeight - 0.5) * 2.0;

                coordX = coordX / zoom + settings.centerX;
                coordY = coordY / zoom + settings.centerY;

                int iterations = 0;
                switch (settings.fractalType)
                {
                    case FractalType::Mandelbrot:
                        iterations = mandelbrotIterations(coordX, coordY);
                        break;
                    case FractalType::Julia:
                        iterations = juliaIterations(coordX, coordY, settings.juliaC_real, settings.juliaC_imag);
                        break;
                    case FractalType::BurningShip:
                        iterations = burningShipIterations(coordX, coordY);
                        break;
                    case FractalType::Tricorn:
                        iterations = tricornIterations(coordX, coordY);
                        break;
                }

                fractalData[y * settings.renderWidth + x] = static_cast<float>(iterations);
            }
        }
    }

    int FractalZoomBackground::mandelbrotIterations(double x0, double y0) const
    {
        double x = 0.0, y = 0.0;
        int iteration = 0;

        while (x * x + y * y <= 4.0 && iteration < settings.maxIterations)
        {
            double xtemp = x * x - y * y + x0;
            y = 2.0 * x * y + y0;
            x = xtemp;
            iteration++;
        }

        return iteration;
    }

    int FractalZoomBackground::juliaIterations(double x0, double y0, double cReal, double cImag) const
    {
        double x = x0, y = y0;
        int iteration = 0;

        while (x * x + y * y <= 4.0 && iteration < settings.maxIterations)
        {
            double xtemp = x * x - y * y + cReal;
            y = 2.0 * x * y + cImag;
            x = xtemp;
            iteration++;
        }

        return iteration;
    }

    int FractalZoomBackground::burningShipIterations(double x0, double y0) const
    {
        double x = 0.0, y = 0.0;
        int iteration = 0;

        while (x * x + y * y <= 4.0 && iteration < settings.maxIterations)
        {
            double xtemp = x * x - y * y + x0;
            y = 2.0 * std::abs(x) * std::abs(y) + y0;
            x = xtemp;
            iteration++;
        }

        return iteration;
    }

    int FractalZoomBackground::tricornIterations(double x0, double y0) const
    {
        double x = 0.0, y = 0.0;
        int iteration = 0;

        while (x * x + y * y <= 4.0 && iteration < settings.maxIterations)
        {
            double xtemp = x * x - y * y + x0;
            y = -2.0 * x * y + y0;  // Conjugate
            x = xtemp;
            iteration++;
        }

        return iteration;
    }

    ImU32 FractalZoomBackground::getIterationColor(int iterations, float smoothValue, float time) const
    {
        if (iterations >= settings.maxIterations)
        {
            return IM_COL32(0, 0, 0, 255);
        }

        float t = static_cast<float>(iterations) + smoothValue;
        t = t / settings.maxIterations;

        if (settings.useColorPalette)
        {
            return paletteColor(t * 2.0f, time);
        }
        else
        {
            // Simple HSV color mapping
            float hue = std::fmod(t * 6.0f + time * 0.1f, 1.0f);
            float sat = 0.8f;
            float val = t < 1.0f ? 0.8f : 0.0f;

            // Convert HSV to RGB
            int h = static_cast<int>(hue * 6.0f);
            float f = hue * 6.0f - h;
            float p = val * (1.0f - sat);
            float q = val * (1.0f - sat * f);
            float t_val = val * (1.0f - sat * (1.0f - f));

            float r, g, b;
            switch (h % 6)
            {
                case 0:
                    r = val;
                    g = t_val;
                    b = p;
                    break;
                case 1:
                    r = q;
                    g = val;
                    b = p;
                    break;
                case 2:
                    r = p;
                    g = val;
                    b = t_val;
                    break;
                case 3:
                    r = p;
                    g = q;
                    b = val;
                    break;
                case 4:
                    r = t_val;
                    g = p;
                    b = val;
                    break;
                case 5:
                    r = val;
                    g = p;
                    b = q;
                    break;
                default:
                    r = g = b = 0.0f;
                    break;
            }

            return IM_COL32(
                static_cast<int>(r * 255),
                static_cast<int>(g * 255),
                static_cast<int>(b * 255),
                255);
        }
    }

    ImU32 FractalZoomBackground::paletteColor(float t, float time) const
    {
        // Palette function similar to shader
        float paletteBase = 0.5f;
        float paletteAmplitude = 0.5f;
        float paletteFreq = 1.0f;
        float palettePhase = 0.263f + std::sin(time * 0.5f) * 0.2f;

        float r = paletteBase + paletteAmplitude * std::cos(Mosaic::MathUtilities::Tau * (paletteFreq * t + palettePhase + time * 0.1f));
        float g = paletteBase + paletteAmplitude * std::cos(Mosaic::MathUtilities::Tau * (paletteFreq * t + palettePhase + 0.416f + time * 0.1f));
        float b = paletteBase + paletteAmplitude * std::cos(Mosaic::MathUtilities::Tau * (paletteFreq * t + palettePhase + 0.557f + time * 0.1f));

        r = std::clamp(r, 0.0f, 1.0f);
        g = std::clamp(g, 0.0f, 1.0f);
        b = std::clamp(b, 0.0f, 1.0f);

        return IM_COL32(
            static_cast<int>(r * 255),
            static_cast<int>(g * 255),
            static_cast<int>(b * 255),
            255);
    }

    void FractalZoomBackground::switchToNextZoomPoint()
    {
        currentZoomPointIndex = (currentZoomPointIndex + 1) % interestingPoints.getCount();
        ZoomPoint const& point = interestingPoints[currentZoomPointIndex];

        targetCenterX = point.x;
        targetCenterY = point.y;
        settings.fractalType = point.type;
        currentZoom = settings.initialZoom;

        // Update Julia set parameters for Julia fractals
        if (point.type == FractalType::Julia)
        {
            static Vector<std::pair<double, double>> juliaConstants = {
                {-0.7269, 0.1889}, {-0.4, 0.6}, {0.285, 0.01}, {-0.8, 0.156}, {-0.75, 0.11}, {-0.1, 0.651}, {0.3, 0.5}, {-1.037, 0.17}};

            int constantIndex = currentZoomPointIndex % juliaConstants.getCount();
            settings.juliaC_real = juliaConstants[constantIndex].first;
            settings.juliaC_imag = juliaConstants[constantIndex].second;
        }

        MOSAIC_LOG_DEBUG("FractalZoomBackground", "Switched to zoom point: {}", point.name);
    }

    void FractalZoomBackground::updateZoomTarget()
    {
        // Smoothly interpolate towards target center
        double lerpFactor = 0.01;
        settings.centerX += (targetCenterX - settings.centerX) * lerpFactor;
        settings.centerY += (targetCenterY - settings.centerY) * lerpFactor;
    }

    unsigned int FractalZoomBackground::compileShader(unsigned int type, char const* source)
    {
        unsigned int shader = glCreateShader(type);
        glShaderSource(shader, 1, &source, nullptr);
        glCompileShader(shader);

        int success;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
        if (!success)
        {
            char infoLog[512];
            glGetShaderInfoLog(shader, 512, nullptr, infoLog);
            MOSAIC_LOG_ERROR("FractalZoomBackground", "Shader compilation failed: {}", infoLog);
            glDeleteShader(shader);
            return 0;
        }

        return shader;
    }

    unsigned int FractalZoomBackground::createShaderProgram()
    {
        unsigned int vertexShader = compileShader(GL_VERTEX_SHADER, vertexShaderSource);
        unsigned int fragmentShader = compileShader(GL_FRAGMENT_SHADER, fragmentShaderSource);

        if (vertexShader == 0 || fragmentShader == 0)
        {
            if (vertexShader != 0)
                glDeleteShader(vertexShader);
            if (fragmentShader != 0)
                glDeleteShader(fragmentShader);
            return 0;
        }

        unsigned int program = glCreateProgram();
        glAttachShader(program, vertexShader);
        glAttachShader(program, fragmentShader);
        glLinkProgram(program);

        int success;
        glGetProgramiv(program, GL_LINK_STATUS, &success);
        if (!success)
        {
            char infoLog[512];
            glGetProgramInfoLog(program, 512, nullptr, infoLog);
            MOSAIC_LOG_ERROR("FractalZoomBackground", "Shader program linking failed: {}", infoLog);
            glDeleteProgram(program);
            program = 0;
        }

        glDeleteShader(vertexShader);
        glDeleteShader(fragmentShader);

        return program;
    }

    void FractalZoomBackground::destroyResources()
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

        rtWidth = rtHeight = 0;
    }
}
