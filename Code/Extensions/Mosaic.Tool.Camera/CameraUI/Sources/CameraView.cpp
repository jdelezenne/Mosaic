#include "CameraView.hpp"
#include "CameraService.hpp"

#include "Mosaic/Graphics/GraphicsUtilities.hpp"
#include "Mosaic/Platform/AudioService.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/ImGui.hpp"
#include "Mosaic/UI/ThemeManager.hpp"
#include "Mosaic/UI/ToolBarLayout.hpp"

#if defined(MOSAIC_PLATFORM_MACOS)
#include "Platform/macOS/ImageWrite.hpp"
#endif

#include <numeric>

namespace Mosaic
{
    CameraView::CameraView()
        : ToolView(UI::ViewLayoutFlags::None)
    {
    }

    CameraView::~CameraView()
    {
        finalize();
    }

    bool CameraView::initialize()
    {
        if (initialized)
        {
            return true;
        }

        service = CameraService::make();
        if (!service)
        {
            return false;
        }

        initialized = true;
        // Prepare audio service lazily
        audio = createPlatformAudioService();
        createFxShader();
        acceptFrames.store(true, std::memory_order_release);
        return true;
    }

    void CameraView::ensureShutterSound()
    {
        if (shutterNumFrames > 0)
        {
            return;
        }
        // Generate a short click/thump-like sound (10 ms white noise envelope)
        shutterSampleRate = 44100;
        shutterChannels = 2;
        int durationMs = 60;
        shutterNumFrames = (shutterSampleRate * durationMs) / 1000;
        if (shutterNumFrames < 1)
            shutterNumFrames = 1;
        shutterSoundBuffer.resize(static_cast<size_t>(shutterNumFrames) * static_cast<size_t>(shutterChannels));
        // Simple envelope: fast attack 5 ms, decay to zero over remaining
        int attackFrames = (shutterSampleRate * 5) / 1000;
        if (attackFrames < 1)
            attackFrames = 1;
        for (int i = 0; i < shutterNumFrames; ++i)
        {
            float t = (i < attackFrames) ? (static_cast<float>(i) / static_cast<float>(attackFrames)) : (1.0f - static_cast<float>(i - attackFrames) / static_cast<float>(std::max(1, shutterNumFrames - attackFrames)));
            if (t < 0.0f)
                t = 0.0f;
            if (t > 1.0f)
                t = 1.0f;
            // White noise in [-0.5,0.5]
            float n = (static_cast<float>(rand()) / static_cast<float>(RAND_MAX)) - 0.5f;
            float s = n * 0.6f * t;
            shutterSoundBuffer[static_cast<size_t>(i) * 2 + 0] = s;
            shutterSoundBuffer[static_cast<size_t>(i) * 2 + 1] = s;
        }
    }

    void CameraView::finalize()
    {
        if (!initialized)
        {
            return;
        }
        shuttingDown = true;
        acceptFrames.store(false, std::memory_order_release);
        if (service)
        {
            service->stop();
            service.reset();
        }
        releaseTexture();
        lastFrame.removeAll();
        frameWidth = 0;
        frameHeight = 0;
        destroyFxResources();
        initialized = false;
    }

    void CameraView::releaseTexture()
    {
        if (previewTextureId != 0)
        {
            unsigned int tex = previewTextureId;
            glDeleteTextures(1, &tex);
            previewTextureId = 0;
            previewWidth = 0;
            previewHeight = 0;
        }
    }

    void CameraView::onFrame(uint8_t const* rgbaPixels, int width, int height)
    {
        if (!acceptFrames.load(std::memory_order_acquire))
        {
            return;
        }

        if (!rgbaPixels || width <= 0 || height <= 0)
        {
            return;
        }
        size_t const expected = static_cast<size_t>(width) * static_cast<size_t>(height) * 4u;
        {
            std::lock_guard<std::mutex> lock(frameMutex);
            lastFrame.replaceAll(rgbaPixels, rgbaPixels + expected);
            frameWidth = width;
            frameHeight = height;
        }
    }

    void CameraView::updateTexture()
    {
        if (lastFrame.isEmpty() || frameWidth <= 0 || frameHeight <= 0)
        {
            return;
        }

        bool const needRecreate = (previewTextureId == 0) || (previewWidth != frameWidth) || (previewHeight != frameHeight);
        if (needRecreate)
        {
            releaseTexture();
            unsigned int tex = 0;
            glGenTextures(1, &tex);
            if (tex == 0)
            {
                return;
            }
            glBindTexture(GL_TEXTURE_2D, tex);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, frameWidth, frameHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, lastFrame.asPointer());
            glBindTexture(GL_TEXTURE_2D, 0);
            previewTextureId = tex;
            previewWidth = frameWidth;
            previewHeight = frameHeight;
        }
        else
        {
            glBindTexture(GL_TEXTURE_2D, previewTextureId);
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, frameWidth, frameHeight, GL_RGBA, GL_UNSIGNED_BYTE, lastFrame.asPointer());
            glBindTexture(GL_TEXTURE_2D, 0);
        }
    }

    void CameraView::renderToolBar()
    {
        UI::Toolbar::begin("CameraToolbar");

        if (ImGui::button("📸"))
        {
            if (captureTimerSec <= 0)
            {
                Vector<uint8_t> rgba;
                int w = 0, h = 0;
                if (service && service->capturePhoto(rgba, w, h))
                {
                    // Add snapshot to strip
                    Snapshot snap;
                    snap.rgba = std::move(rgba);
                    snap.width = w;
                    snap.height = h;
                    // Apply current effect to pixel data before creating texture
                    applyEffectToSnapshot(snap);
                    unsigned int tex = 0;
                    glGenTextures(1, &tex);

                    if (tex != 0)
                    {
                        glBindTexture(GL_TEXTURE_2D, tex);
                        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                        // Bind the captured image explicitly to ensure texture matches the snapshot
                        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, snap.rgba.asPointer());
                        glBindTexture(GL_TEXTURE_2D, 0);
                        snap.textureId = tex;
                    }
                    snapshots.emplaceLast(std::move(snap));
                    selectedSnapshot = static_cast<int>(snapshots.getCount()) - 1;
                    scrollSnapshotsToEnd = true;

                    // Trigger flash effect (optional)
                    if (enableFlash)
                    {
                        flashActive = true;
                        flashStartTime = ImGui::GetTime();
                    }
                    // Shutter sound (optional)
                    if (enableShutterSound)
                    {
                        ensureShutterSound();
                        if (audio && !shutterSoundBuffer.isEmpty() && shutterNumFrames > 0)
                        {
                            audio->play(shutterSoundBuffer.asPointer(), (size_t)shutterNumFrames, shutterSampleRate, shutterChannels);
                        }
                    }
                }
            }
            else
            {
                capturePending = true;
                captureTriggerTime = ImGui::GetTime() + static_cast<double>(captureTimerSec);
            }
        }

        if (ImGui::isItemHovered())
        {
            ImGui::setTooltip("Capture Photo");
        }

        ImGui::sameLine();
        bool const hasSnapshots = !snapshots.isEmpty();
        ImGui::beginDisabled(!hasSnapshots);
        if (ImGui::button((String(UI::Codicon::Trashcan) + " Clear")))
        {
            snapshots.removeAll();
            hoveredSnapshot = -1;
            contextSnapshot = -1;
            selectedSnapshot = -1;
            scrollSnapshotsToEnd = false;
        }
        ImGui::endDisabled();

        // Options dropdown
        ImGui::sameLine();
        optionsDropdown.render(
            "CameraOptions",
            []() -> bool
            {
                return ImGui::button("$(tools) Options");
            },
            [this]()
            {
                renderOptionsMenu();
            });

        // Effects dropdown
        ImGui::sameLine();
        effectsDropdown.render(
            "CameraEffects",
            []() -> bool
            {
                return ImGui::button("$(paintcan) Effects");
            },
            [this]()
            {
                renderEffectsMenu();
            });

        UI::Toolbar::end();
    }

    void CameraView::renderOptionsMenu()
    {
        ImGui::text("Capture");
        ImGui::separator();
        // Timer options
        static int selectedIdx = 0;
        const char* labels[] = {"None", "1 s", "2 s", "3 s", "4 s", "5 s"};
        int values[] = {0, 1, 2, 3, 4, 5};
        selectedIdx = 0;
        for (int i = 0; i < 6; ++i)
        {
            bool sel = (captureTimerSec == values[i]);
            if (ImGui::selectable(labels[i], sel))
            {
                captureTimerSec = values[i];
            }
        }

        ImGui::separator();
        ImGui::checkbox("Enable Flash", &enableFlash);
        ImGui::checkbox("Shutter Sound", &enableShutterSound);
        ImGui::checkbox("Show Countdown", &showCountdownOverlay);
        ImGui::separator();
        // Effects removed from Options popup per UX

        ImGui::separator();
        ImGui::checkbox("Mirror Camera", &mirrorred);
        ImGui::text("Flash Scope");
        int scopeIdx = 0;
        switch (flashScope)
        {
            case FlashScope::View:
                scopeIdx = 0;
                break;
            case FlashScope::Window:
                scopeIdx = 1;
                break;
        }
        const char* scopeLabels[] = {"View", "Window"};
        if (ImGui::beginCombo("##flashscope", scopeLabels[scopeIdx]))
        {
            for (int i = 0; i < 2; ++i)
            {
                bool sel = i == scopeIdx;
                if (ImGui::selectable(scopeLabels[i], sel))
                {
                    scopeIdx = i;
                    flashScope = (i == 0) ? FlashScope::View : FlashScope::Window;
                }
            }
            ImGui::endCombo();
        }
    }

    void CameraView::renderEffectsMenu()
    {
        ImGui::text("Effects");
        ImGui::separator();
        int idx = 0;
        switch (currentEffect)
        {
            case Effect::None:
                idx = 0;
                break;
            case Effect::Grayscale:
                idx = 1;
                break;
            case Effect::Sepia:
                idx = 2;
                break;
            case Effect::Pixelate:
                idx = 3;
                break;
            case Effect::Thermal:
                idx = 4;
                break;
            case Effect::XRay:
                idx = 5;
                break;
            case Effect::ChromaticAberration:
                idx = 6;
                break;
            case Effect::CRT:
                idx = 7;
                break;
            case Effect::NightVision:
                idx = 8;
                break;
            case Effect::Halftone:
                idx = 9;
                break;
        }
        const char* labels[] = {"None", "Grayscale", "Sepia", "Pixelate", "Thermal", "X-Ray", "Chromatic Aberration", "CRT", "Night Vision", "Halftone"};

        for (int i = 0; i < 10; ++i)
        {
            bool sel = (i == idx);
            if (ImGui::selectable(labels[i], sel))
            {
                idx = i;
                switch (i)
                {
                    case 0:
                        currentEffect = Effect::None;
                        break;
                    case 1:
                        currentEffect = Effect::Grayscale;
                        break;
                    case 2:
                        currentEffect = Effect::Sepia;
                        break;
                    case 3:
                        currentEffect = Effect::Pixelate;
                        break;
                    case 4:
                        currentEffect = Effect::Thermal;
                        break;
                    case 5:
                        currentEffect = Effect::XRay;
                        break;
                    case 6:
                        currentEffect = Effect::ChromaticAberration;
                        break;
                    case 7:
                        currentEffect = Effect::CRT;
                        break;
                    case 8:
                        currentEffect = Effect::NightVision;
                        break;
                    case 9:
                        currentEffect = Effect::Halftone;
                        break;
                }
            }
        }
    }

    void CameraView::applyGrayscaleCPU(Vector<uint8_t>& rgba, int width, int height)
    {
        size_t total = static_cast<size_t>(width) * static_cast<size_t>(height);
        for (size_t i = 0; i < total; ++i)
        {
            uint8_t* p = &rgba[i * 4];
            uint8_t r = p[0];
            uint8_t g = p[1];
            uint8_t b = p[2];
            uint8_t y = static_cast<uint8_t>((static_cast<int>(r) * 299 + static_cast<int>(g) * 587 + static_cast<int>(b) * 114) / 1000);
            p[0] = p[1] = p[2] = y;
        }
    }

    bool CameraView::createFxShader()
    {
        if (fxProgram != 0)
            return true;
        const char* vs = R"GLSL(
            #version 330 core
            layout(location=0) in vec2 aPos;
            layout(location=1) in vec2 aUV;
            out vec2 vUV;
            void main(){ vUV=aUV; gl_Position=vec4(aPos,0,1); }
        )GLSL";
        const char* fs = R"GLSL(
            #version 330 core
            in vec2 vUV;
            uniform sampler2D uTex;
            uniform int uMode; // 0=grayscale, 1=sepia, 2=pixelate, 3=thermal, 4=xray, 5=chromatic, 6=crt, 7=nightvision, 8=halftone
            uniform int uPixelSize;
            uniform vec2 uOutSize;
            uniform vec2 uGridCount; // blocks count along X and Y (integers encoded as floats)
            uniform float uChromStrength;
            uniform float uChromRadius;
            uniform float uCRTIntensity;
            uniform float uCRTCurvature;
            uniform float uNVGain;
            uniform float uNVNoise;
            uniform float uTime;
            uniform float uHalfDotSizePx;
            uniform float uHalfAngleDeg;
            uniform float uHalfContrast;
            out vec4 FragColor;
            void main(){
                vec4 c = texture(uTex, vUV);
                if (uMode == 0) {
                    float y = dot(c.rgb, vec3(0.299, 0.587, 0.114));
                    FragColor = vec4(vec3(y), c.a);
                } else if (uMode == 1) {
                    vec3 s;
                    s.r = dot(c.rgb, vec3(0.393, 0.769, 0.189));
                    s.g = dot(c.rgb, vec3(0.349, 0.686, 0.168));
                    s.b = dot(c.rgb, vec3(0.272, 0.534, 0.131));
                    FragColor = vec4(s, c.a);
                } else if (uMode == 2) {
                    vec2 grid = max(vec2(1.0), uGridCount);
                    vec2 uv = (floor(vUV * grid) + 0.5) / grid;
                    vec3 p = texture(uTex, uv).rgb;
                    FragColor = vec4(p, c.a);
                } else if (uMode == 3) {
                    // Thermal: piecewise gradient (blue -> cyan -> yellow -> orange -> white)
                    float y = clamp(dot(c.rgb, vec3(0.299, 0.587, 0.114)), 0.0, 1.0);
                    // Increase contrast a bit
                    y = pow(y, 0.85);
                    vec3 g0 = vec3(0.02, 0.00, 0.20);  // deep blue
                    vec3 g1 = vec3(0.00, 0.70, 1.00);  // cyan
                    vec3 g2 = vec3(1.00, 1.00, 0.00);  // yellow
                    vec3 g3 = vec3(1.00, 0.50, 0.00);  // orange
                    vec3 g4 = vec3(1.00, 1.00, 1.00);  // white
                    float t = y * 4.0;
                    float seg = floor(t);
                    float f = clamp(t - seg, 0.0, 1.0);
                    vec3 a = (seg < 1.0) ? g0 : (seg < 2.0) ? g1 : (seg < 3.0) ? g2 : g3;
                    vec3 b = (seg < 1.0) ? g1 : (seg < 2.0) ? g2 : (seg < 3.0) ? g3 : g4;
                    vec3 col = mix(a, b, f);
                    FragColor = vec4(col, c.a);
                } else if (uMode == 4) {
                    // X-Ray: invert luminance, tint cyan
                    float y = 1.0 - dot(c.rgb, vec3(0.299, 0.587, 0.114));
                    vec3 col = vec3(0.0, 1.0, 1.0) * y;
                    FragColor = vec4(col, c.a);
                } else if (uMode == 5) {
                    // Chromatic aberration: per-channel radial UV offset
                    vec2 center = vec2(0.5, 0.5);
                    vec2 d = vUV - center;
                    float r = length(d);
                    float f = clamp(r / max(1e-5, uChromRadius), 0.0, 1.0);
                    float falloff = f * f;
                    vec2 dir = (r > 1e-5) ? (d / r) : vec2(0.0);
                    vec2 offs = dir * (uChromStrength * falloff);
                    vec3 col;
                    col.r = texture(uTex, clamp(vUV + offs, 0.0, 1.0)).r;
                    col.g = texture(uTex, vUV).g;
                    col.b = texture(uTex, clamp(vUV - offs, 0.0, 1.0)).b;
                    FragColor = vec4(col, c.a);
                } else if (uMode == 6) {
                    // CRT: slight curvature + horizontal scanlines
                    vec2 center = vec2(0.5, 0.5);
                    vec2 d = vUV - center;
                    float r2 = dot(d, d);
                    float k = uCRTCurvature; // small value ~0..0.3
                    vec2 uvWarp = center + d * (1.0 + k * r2);
                    // Sample with clamp at edges
                    vec4 col = texture(uTex, clamp(uvWarp, 0.0, 1.0));
                    // Scanlines based on output height
                    float pi = 3.14159265;
                    float scan = 1.0 - uCRTIntensity * (0.5 - 0.5 * cos(uvWarp.y * uOutSize.y * pi));
                    col.rgb *= scan;
                    FragColor = col;
                } else if (uMode == 7) {
                    // Night vision: green mapping + noise, adjustable gain
                    float y = dot(c.rgb, vec3(0.299, 0.587, 0.114));
                    float boosted = clamp(y * uNVGain, 0.0, 1.0);
                    // Simple hash noise based on UV and time
                    vec2 ncoord = vUV * uOutSize * 1.5 + vec2(uTime * 37.0, uTime * 29.0);
                    float n = fract(sin(dot(ncoord, vec2(12.9898,78.233))) * 43758.5453);
                    float noisy = clamp(boosted + (n - 0.5) * uNVNoise, 0.0, 1.0);
                    vec3 green = vec3(0.0, noisy, 0.0);
                    FragColor = vec4(green, c.a);
                } else if (uMode == 8) {
                    // Halftone: circular dots with screen angle, size by luminance
                    float angle = radians(uHalfAngleDeg);
                    float ca = cos(angle), sa = sin(angle);
                    vec2 uv = vUV - vec2(0.5);
                    vec2 uvR = vec2(ca*uv.x - sa*uv.y, sa*uv.x + ca*uv.y) + vec2(0.5);
                    float cell = max(1.0, uHalfDotSizePx);
                    vec2 st = uvR * (uOutSize / cell);
                    vec2 cellCenter = floor(st) + vec2(0.5);
                    vec2 local = st - cellCenter;
                    float lum = dot(texture(uTex, vUV).rgb, vec3(0.299, 0.587, 0.114));
                    float l = clamp((lum - 0.5) * uHalfContrast + 0.5, 0.0, 1.0);
                    float rMax = 0.5;
                    float radius = rMax * (1.0 - l);
                    float d = length(local);
                    float ink = 1.0 - smoothstep(radius, radius - 0.12, d);
                    vec3 outc = vec3(1.0 - ink);
                    FragColor = vec4(outc, c.a);
                }
            }
        )GLSL";
        fxProgram = Graphics::ShaderUtilities::createProgram(vs, fs);
        return fxProgram != 0;
    }

    void CameraView::ensureFxResources(int width, int height)
    {
        if (fxFbo == 0)
            glGenFramebuffers(1, &fxFbo);
        if (fxTex == 0 || fxW != width || fxH != height)
        {
            if (fxTex != 0)
            {
                GLuint t = fxTex;
                glDeleteTextures(1, &t);
            }
            glGenTextures(1, &fxTex);
            glBindTexture(GL_TEXTURE_2D, fxTex);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
            glBindTexture(GL_TEXTURE_2D, 0);
            fxW = width;
            fxH = height;
        }
    }

    void CameraView::destroyFxResources()
    {
        if (fxTex)
        {
            GLuint t = fxTex;
            glDeleteTextures(1, &t);
            fxTex = 0;
        }

        if (fxFbo)
        {
            GLuint f = fxFbo;
            glDeleteFramebuffers(1, &f);
            fxFbo = 0;
        }

        if (fxProgram)
        {
            GLuint p = fxProgram;
            glDeleteProgram(p);
            fxProgram = 0;
        }
        fxW = fxH = 0;
    }

    unsigned int CameraView::applyEffectPass(unsigned int srcTexture, int width, int height, int mode)
    {
        if (!createFxShader())
            return srcTexture;
        ensureFxResources(width, height);
        glBindFramebuffer(GL_FRAMEBUFFER, fxFbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, fxTex, 0);
        glViewport(0, 0, width, height);
        glUseProgram(fxProgram);
        // Preserve hard edges when pixelating
        glBindTexture(GL_TEXTURE_2D, fxTex);
        if (mode == 2)
        {
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        }
        else
        {
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        }
        glBindTexture(GL_TEXTURE_2D, 0);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, srcTexture);
        GLint loc = glGetUniformLocation(fxProgram, "uTex");
        if (loc >= 0)
            glUniform1i(loc, 0);
        GLint locMode = glGetUniformLocation(fxProgram, "uMode");
        if (locMode >= 0)
            glUniform1i(locMode, mode);
        GLint locPix = glGetUniformLocation(fxProgram, "uPixelSize");
        if (locPix >= 0)
            glUniform1i(locPix, effectPixelSize);

        GLint locOut = glGetUniformLocation(fxProgram, "uOutSize");
        if (locOut >= 0)
            glUniform2f(locOut, (float)width, (float)height);
        // Chromatic aberration uniforms
        GLint locChromS = glGetUniformLocation(fxProgram, "uChromStrength");
        if (locChromS >= 0)
            glUniform1f(locChromS, chromaticStrength);
        GLint locChromR = glGetUniformLocation(fxProgram, "uChromRadius");
        if (locChromR >= 0)
            glUniform1f(locChromR, chromaticRadius);
        // CRT uniforms
        GLint locCRTInt = glGetUniformLocation(fxProgram, "uCRTIntensity");
        if (locCRTInt >= 0)
            glUniform1f(locCRTInt, crtScanIntensity);
        GLint locCRTCurv = glGetUniformLocation(fxProgram, "uCRTCurvature");
        if (locCRTCurv >= 0)
            glUniform1f(locCRTCurv, crtCurvature);
        // Night vision uniforms
        GLint locNVGain = glGetUniformLocation(fxProgram, "uNVGain");
        if (locNVGain >= 0)
            glUniform1f(locNVGain, nightVisionGain);
        GLint locNVNoise = glGetUniformLocation(fxProgram, "uNVNoise");
        if (locNVNoise >= 0)
            glUniform1f(locNVNoise, nightVisionNoise);
        GLint locTime = glGetUniformLocation(fxProgram, "uTime");
        if (locTime >= 0)
            glUniform1f(locTime, (float)ImGui::GetTime());
        // Halftone uniforms
        GLint locHalfSize = glGetUniformLocation(fxProgram, "uHalfDotSizePx");
        if (locHalfSize >= 0)
            glUniform1f(locHalfSize, (float)halftoneDotSizePx);
        GLint locHalfAngle = glGetUniformLocation(fxProgram, "uHalfAngleDeg");
        if (locHalfAngle >= 0)
            glUniform1f(locHalfAngle, halftoneAngleDeg);
        GLint locHalfContrast = glGetUniformLocation(fxProgram, "uHalfContrast");
        if (locHalfContrast >= 0)
            glUniform1f(locHalfContrast, halftoneContrast);

        // Provide a grid that fits the output exactly so blocks are complete (no cropped tiles)
        if (mode == 2)
        {
            int desiredBlocksX = std::max(1, effectPixelSize);
            int w = std::max(1, width);
            int h = std::max(1, height);
            int g = std::gcd(w, h);
            int targetSize = std::max(1, w / desiredBlocksX);
            int bestD = 1;
            int bestDiff = std::abs(bestD - targetSize);

            for (int i = 1; i * i <= g; ++i)
            {
                if (g % i == 0)
                {
                    int d1 = i;
                    int d2 = g / i;
                    int diff1 = std::abs(d1 - targetSize);

                    if (diff1 < bestDiff)
                    {
                        bestDiff = diff1;
                        bestD = d1;
                    }
                    int diff2 = std::abs(d2 - targetSize);

                    if (diff2 < bestDiff)
                    {
                        bestDiff = diff2;
                        bestD = d2;
                    }
                }
            }
            int blocksX = std::max(1, w / bestD);
            int blocksY = std::max(1, h / bestD);
            GLint locGrid = glGetUniformLocation(fxProgram, "uGridCount");
            if (locGrid >= 0)
                glUniform2f(locGrid, (float)blocksX, (float)blocksY);
        }
        float verts[] = {
            -1, -1, 0, 0, 1, -1, 1, 0, 1, 1, 1, 1, -1, 1, 0, 1};
        unsigned int inds[] = {0, 1, 2, 0, 2, 3};
        GLuint vao = 0, vbo = 0, ebo = 0;
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glGenBuffers(1, &ebo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(inds), inds, GL_STATIC_DRAW);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));
        glEnableVertexAttribArray(1);
        glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);
        glBindVertexArray(0);
        glDeleteVertexArrays(1, &vao);
        glDeleteBuffers(1, &vbo);
        glDeleteBuffers(1, &ebo);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glUseProgram(0);
        return fxTex;
    }

    void CameraView::renderEffectToRGBA(Vector<uint8_t>& rgba, int width, int height, int mode)
    {
        if (!createFxShader())
            return;
        ensureFxResources(width, height);
        // Upload input buffer to a temporary texture
        GLuint inTex = 0;
        glGenTextures(1, &inTex);
        glBindTexture(GL_TEXTURE_2D, inTex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.asPointer());
        // Render effect into fxTex
        GLuint outTex = applyEffectPass(inTex, width, height, mode);
        // Read back to RGBA buffer
        glBindFramebuffer(GL_FRAMEBUFFER, fxFbo);
        glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, rgba.asMutablePointer());
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        // Cleanup temp texture
        if (inTex)
        {
            GLuint t = inTex;
            glDeleteTextures(1, &t);
        }
    }

    void CameraView::applyEffectToSnapshot(Snapshot& s)
    {
        if (currentEffect == Effect::None)
            return;
        // CPU fallback for export to avoid GL readbacks here; could do GPU FBO + readpixels later
        int mode = -1;
        switch (currentEffect)
        {
            case Effect::None:
                mode = -1;
                break;
            case Effect::Grayscale:
                mode = 0;
                break;
            case Effect::Sepia:
                mode = 1;
                break;
            case Effect::Pixelate:
                mode = 2;
                break;
            case Effect::Thermal:
                mode = 3;
                break;
            case Effect::XRay:
                mode = 4;
                break;
            case Effect::ChromaticAberration:
                mode = 5;
                break;
            case Effect::CRT:
                mode = 6;
                break;
            case Effect::NightVision:
                mode = 7;
                break;
            case Effect::Halftone:
                mode = 8;
                break;
        }

        if (mode >= 0)
        {
            renderEffectToRGBA(s.rgba, s.width, s.height, mode);
        }
        // Refresh the snapshot texture
        if (s.textureId != 0)
        {
            glBindTexture(GL_TEXTURE_2D, s.textureId);
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, s.width, s.height, GL_RGBA, GL_UNSIGNED_BYTE, s.rgba.asPointer());
            glBindTexture(GL_TEXTURE_2D, 0);
        }
    }

    void CameraView::onActivate()
    {
        if (!initialized)
        {
            return;
        }

        if (service && !service->isRunning())
        {
            auto cb = [this](uint8_t const* rgba, int w, int h)
            {
                onFrame(rgba, w, h);
            };
            service->start(cb);
        }
    }

    void CameraView::onDeactivate()
    {
        if (!initialized)
        {
            return;
        }

        if (service && service->isRunning())
        {
            service->stop();
        }
    }

    void CameraView::renderContent()
    {
        if (!initialized)
        {
            return;
        }

        ImGui::pushStyleVar(ImGui::StyleVar::WindowPadding, ImVec2(4, 4));
        if (ImGui::beginChild("CameraContent", ImVec2(0, 0), ImGui::ChildFlags::None, ImGui::WindowFlags::NoScrollbar | ImGui::WindowFlags::NoScrollWithMouse))
        {
            renderToolBar();
            ImGui::separator();

            // Pull pending frame on the render thread and update the GL texture
            {
                std::lock_guard<std::mutex> lock(frameMutex);
                if (!lastFrame.isEmpty())
                {
                    updateTexture();
                }
            }

            // Handle pending timed capture
            if (capturePending)
            {
                double now = ImGui::GetTime();
                if (now >= captureTriggerTime)
                {
                    capturePending = false;
                    // Perform capture
                    Vector<uint8_t> rgba;
                    int w = 0, h = 0;

                    if (service && service->capturePhoto(rgba, w, h))
                    {
                        Snapshot snap;
                        snap.rgba = std::move(rgba);
                        snap.width = w;
                        snap.height = h;
                        applyEffectToSnapshot(snap);
                        unsigned int tex = 0;
                        glGenTextures(1, &tex);
                        if (tex != 0)
                        {
                            glBindTexture(GL_TEXTURE_2D, tex);
                            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, snap.rgba.asPointer());
                            glBindTexture(GL_TEXTURE_2D, 0);
                            snap.textureId = tex;
                        }
                        applyEffectToSnapshot(snap);
                        applyEffectToSnapshot(snap);
                        snapshots.emplaceLast(std::move(snap));
                        selectedSnapshot = static_cast<int>(snapshots.getCount()) - 1;
                        scrollSnapshotsToEnd = true;

                        if (enableFlash)
                        {
                            flashActive = true;
                            flashStartTime = now;
                        }

                        if (enableShutterSound)
                        {
                            ensureShutterSound();

                            if (audio && !shutterSoundBuffer.isEmpty() && shutterNumFrames > 0)
                            {
                                audio->play(shutterSoundBuffer.asPointer(), (size_t)shutterNumFrames, shutterSampleRate, shutterChannels);
                            }
                        }
                    }
                }
            }

            ImVec2 avail = ImGui::getContentSize();
            float effectiveAvailY = avail.y;
            {
                bool const hasSnapshots = !snapshots.isEmpty();
                float const snapshotReserved = hasSnapshots ? (ImGui::getStyle().ItemSpacing.y + 96.0f + 16.0f) : 0.0f;
                float const sliderBlockH = ImGui::getStyle().ItemSpacing.y + ImGui::GetFrameHeight() + 6.0f;
                float const pixelateReserved = (currentEffect == Effect::Pixelate) ? sliderBlockH : 0.0f;
                float const chromReserved = (currentEffect == Effect::ChromaticAberration) ? (sliderBlockH * 2.0f) : 0.0f;
                float const crtReserved = (currentEffect == Effect::CRT) ? (sliderBlockH * 2.0f) : 0.0f;
                float const nvReserved = (currentEffect == Effect::NightVision) ? (sliderBlockH * 2.0f) : 0.0f;
                float const halfReserved = (currentEffect == Effect::Halftone) ? (sliderBlockH * 3.0f) : 0.0f;
                effectiveAvailY = std::max(0.0f, avail.y - snapshotReserved - pixelateReserved - chromReserved - crtReserved - nvReserved - halfReserved);
            }

            if (previewTextureId != 0 && previewWidth > 0 && previewHeight > 0)
            {
                float const aspect = static_cast<float>(previewWidth) / static_cast<float>(previewHeight);
                float drawW = avail.x;
                float drawH = drawW / aspect;
                if (drawH > effectiveAvailY)
                {
                    drawH = effectiveAvailY;
                    drawW = drawH * aspect;
                }

                ImVec2 uv0 = ImVec2(0, 0);
                ImVec2 uv1 = ImVec2(1, 1);
                if (mirrorred)
                {
                    uv0.x = 1;
                    uv1.x = 0;
                }
                unsigned int texToDraw = previewTextureId;
                if (currentEffect != Effect::None)
                {
                    int mode = 0;
                    switch (currentEffect)
                    {
                        case Effect::Grayscale:
                            mode = 0;
                            break;
                        case Effect::Sepia:
                            mode = 1;
                            break;
                        case Effect::Pixelate:
                            mode = 2;
                            break;
                        case Effect::Thermal:
                            mode = 3;
                            break;
                        case Effect::XRay:
                            mode = 4;
                            break;
                        case Effect::ChromaticAberration:
                            mode = 5;
                            break;
                        case Effect::CRT:
                            mode = 6;
                            break;
                        case Effect::NightVision:
                            mode = 7;
                            break;
                        case Effect::Halftone:
                            mode = 8;
                            break;
                        default:
                            mode = 0;
                            break;
                    }
                    texToDraw = applyEffectPass(previewTextureId, previewWidth, previewHeight, mode);
                }
                ImGui::Image(reinterpret_cast<void*>(static_cast<intptr_t>(texToDraw)), ImVec2(drawW, drawH), uv0, uv1);
                if (currentEffect == Effect::Pixelate)
                {
                    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 6.0f);
                    ImGui::setNextItemWidth(drawW);
                    ImGui::SliderInt("##pixel_blocks", &effectPixelSize, 10, 200, "Blocks: %d");
                }
                else if (currentEffect == Effect::ChromaticAberration)
                {
                    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 6.0f);
                    ImGui::setNextItemWidth(drawW);
                    ImGui::SliderFloat("##chrom_strength", &chromaticStrength, 0.0f, 0.05f, "Strength: %.3f");
                    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 6.0f);
                    ImGui::setNextItemWidth(drawW);
                    ImGui::SliderFloat("##chrom_radius", &chromaticRadius, 0.1f, 1.5f, "Radius: %.2f");
                }
                else if (currentEffect == Effect::CRT)
                {
                    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 6.0f);
                    ImGui::setNextItemWidth(drawW);
                    ImGui::SliderFloat("##crt_intensity", &crtScanIntensity, 0.0f, 1.0f, "Scanlines: %.2f");
                    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 6.0f);
                    ImGui::setNextItemWidth(drawW);
                    ImGui::SliderFloat("##crt_curvature", &crtCurvature, 0.0f, 0.4f, "Curvature: %.2f");
                }
                else if (currentEffect == Effect::NightVision)
                {
                    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 6.0f);
                    ImGui::setNextItemWidth(drawW);
                    ImGui::SliderFloat("##nv_gain", &nightVisionGain, 1.0f, 6.0f, "Gain: %.2f");
                    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 6.0f);
                    ImGui::setNextItemWidth(drawW);
                    ImGui::SliderFloat("##nv_noise", &nightVisionNoise, 0.0f, 0.6f, "Noise: %.2f");
                }
                else if (currentEffect == Effect::Halftone)
                {
                    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 6.0f);
                    ImGui::setNextItemWidth(drawW);
                    ImGui::SliderInt("##half_size", &halftoneDotSizePx, 4, 64, "Dot size: %d px");
                    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 6.0f);
                    ImGui::setNextItemWidth(drawW);
                    ImGui::SliderFloat("##half_angle", &halftoneAngleDeg, 0.0f, 90.0f, "Angle: %.1f°");
                    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 6.0f);
                    ImGui::setNextItemWidth(drawW);
                    ImGui::SliderFloat("##half_contrast", &halftoneContrast, 0.0f, 2.0f, "Contrast: %.2f");
                }
            }

            // Overlay flash: fades out over flashDuration seconds
            if (flashActive)
            {
                double t = ImGui::GetTime() - flashStartTime;
                if (t >= 0.0 && t < flashDuration)
                {
                    float a = 1.0f - static_cast<float>(t / flashDuration);
                    // View-level flash
                    if (flashScope == FlashScope::View)
                    {
                        ImDrawList* dl = ImGui::GetWindowDrawList();
                        ImVec2 min = ImGui::GetWindowPos();
                        ImVec2 max = ImVec2(min.x + ImGui::GetWindowContentRegionMax().x, min.y + ImGui::GetWindowContentRegionMax().y);
                        dl->AddRectFilled(min, max, ImGui::getColorU32(ImVec4(1, 1, 1, a)));
                    }
                    // Window-level flash (approximate): draw full-viewport overlay in main docking window
                    else if (flashScope == FlashScope::Window)
                    {
                        ImDrawList* fg = ImGui::GetForegroundDrawList();
                        ImGuiViewport* vp = ImGui::GetMainViewport();
                        ImVec2 pos = vp->Pos;
                        ImVec2 size = vp->Size;
                        fg->AddRectFilled(pos, ImVec2(pos.x + size.x, pos.y + size.y), ImGui::getColorU32(ImVec4(1, 1, 1, a)));
                    }
                }
                else
                {
                    flashActive = false;
                }
            }

            // Countdown overlay when pending capture
            if (capturePending && showCountdownOverlay)
            {
                double now2 = ImGui::GetTime();
                double remaining = std::max(0.0, captureTriggerTime - now2);
                int remainingInt = static_cast<int>(std::ceil(remaining));

                ImDrawList* dl = nullptr;
                ImVec2 center;
                if (flashScope == FlashScope::View)
                {
                    // Center within the current view
                    dl = ImGui::GetForegroundDrawList();
                    ImVec2 winPos = ImGui::GetWindowPos();
                    ImVec2 winSize = ImGui::GetWindowSize();
                    center = ImVec2(winPos.x + winSize.x * 0.5f, winPos.y + winSize.y * 0.5f);
                }
                else
                {
                    // Center within the main viewport
                    dl = ImGui::GetForegroundDrawList();
                    ImGuiViewport* vp2 = ImGui::GetMainViewport();
                    center = ImVec2(vp2->Pos.x + vp2->Size.x * 0.5f, vp2->Pos.y + vp2->Size.y * 0.35f);
                }

                float radius = 60.0f;
                float thickness = 6.0f;
                // Ring background
                dl->AddCircle(center, radius, ImGui::getColorU32(ImVec4(1, 1, 1, 0.2f)), 64, thickness);
                // Ring progress
                double total = static_cast<double>(std::max(1, captureTimerSec));
                float t = static_cast<float>(1.0 - std::clamp(remaining / total, 0.0, 1.0));
                dl->PathClear();
                int segments = 64;
                float a0 = -IM_PI / 2.0f;
                float a1 = a0 + t * IM_PI * 2.0f;
                for (int i = 0; i <= segments; ++i)
                {
                    float a = a0 + (a1 - a0) * (static_cast<float>(i) / static_cast<float>(segments));
                    dl->PathLineTo(ImVec2(center.x + std::cos(a) * radius, center.y + std::sin(a) * radius));
                }
                dl->PathStroke(ImGui::getColorU32(ImVec4(1, 1, 1, 0.8f)), 0, thickness);
                // Big number
                char buf[8];
                snprintf(buf, sizeof(buf), "%d", std::max(0, remainingInt));
                ImVec2 textSize = ImGui::measureText(buf);
                ImVec2 textPos = ImVec2(center.x - textSize.x * 0.5f, center.y - textSize.y * 0.5f);
                dl->AddText(textPos, ImGui::getColorU32(ImVec4(1, 1, 1, 0.95f)), buf);
            }

            // Snapshot strip
            bool const hasSnapshots = !snapshots.isEmpty();
            if (hasSnapshots)
            {
                float const thumbH = 96.0f;
                if (ImGui::beginChild("CameraSnapshots", ImVec2(0, thumbH + 16.0f), ImGui::ChildFlags::None, ImGui::WindowFlags::HorizontalScrollbar))
                {
                    // Defer auto-scroll until after content is populated for reliability

                    for (int i = 0; i < static_cast<int>(snapshots.getCount()); ++i)
                    {
                        auto& s = snapshots[i];
                        ImGui::pushID(i);
                        if (s.textureId == 0 || s.width <= 0 || s.height <= 0)
                        {
                            ImGui::popID();
                            continue;
                        }
                        float aspect = static_cast<float>(s.width) / static_cast<float>(s.height);
                        float drawH = thumbH;
                        float drawW = drawH * aspect;
                        ImVec2 start = ImGui::GetCursorScreenPos();
                        // Draw snapshot with selectable behavior
                        ImGui::invisibleButton("##select", ImVec2(drawW, drawH));
                        if (ImGui::isItemClicked(ImGui::MouseButton::Left) || ImGui::isItemClicked(ImGui::MouseButton::Right))
                        {
                            selectedSnapshot = i;
                        }
                        // Context menu on the same selectable area with codicons
                        if (ImGui::beginPopupContextItem("ctx"))
                        {
                            if (ImGui::menuItem((String(UI::Codicon::Export) + " Export...")))
                            {
                                if (auto* systemService = tryGetService<SystemService>())
                                {
                                    // Build default filename like: "Photo on 2025-09-09 at 6.25.png"
                                    String pictures = systemService->getKnownFolderPath(SystemService::KnownFolder::Pictures);
                                    char name[128];
                                    std::time_t now = std::time(nullptr);
                                    std::tm lt = *std::localtime(&now);
                                    int hour = lt.tm_hour;  // 0..23
                                    int minute = lt.tm_min; // 0..59
                                    // No leading zero for hour; minutes padded to 2 digits
                                    std::snprintf(name, sizeof(name), "Photo on %04d-%02d-%02d at %d.%02d.png", lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday, hour, minute);
                                    String def = pictures;
                                    if (!def.isEmpty() && def.back() != '/' && def.back() != '\\')
                                        def += "/";
                                    def += name;
                                    String path = systemService->showSaveFileDialog("Export Photo", def);
                                    if (!path.isEmpty())
                                    {
#if defined(MOSAIC_PLATFORM_MACOS)
                                        // Prepare buffer with current effect and mirroring
                                        Vector<uint8_t> out = s.rgba;
                                        // Apply effect
                                        if (currentEffect == Effect::Grayscale)
                                        {
                                            applyGrayscaleCPU(out, s.width, s.height);
                                        }
                                        else if (currentEffect == Effect::Sepia)
                                        {
                                            size_t total = static_cast<size_t>(s.width) * static_cast<size_t>(s.height);
                                            for (size_t i = 0; i < total; ++i)
                                            {
                                                uint8_t* p = &out[i * 4];
                                                float r = p[0] / 255.0f;
                                                float g = p[1] / 255.0f;
                                                float b = p[2] / 255.0f;
                                                float sr = r * 0.393f + g * 0.769f + b * 0.189f;
                                                float sg = r * 0.349f + g * 0.686f + b * 0.168f;
                                                float sb = r * 0.272f + g * 0.534f + b * 0.131f;
                                                p[0] = (uint8_t)(std::min(1.0f, sr) * 255.0f);
                                                p[1] = (uint8_t)(std::min(1.0f, sg) * 255.0f);
                                                p[2] = (uint8_t)(std::min(1.0f, sb) * 255.0f);
                                            }
                                        }
                                        // Mirror if needed
                                        if (mirrorred)
                                        {
                                            Vector<uint8_t> flipped;
                                            flipped.resize(static_cast<size_t>(s.width) * static_cast<size_t>(s.height) * 4u);
                                            for (int y = 0; y < s.height; ++y)
                                            {
                                                for (int x = 0; x < s.width; ++x)
                                                {
                                                    int sx = s.width - 1 - x;
                                                    size_t src = (static_cast<size_t>(y) * static_cast<size_t>(s.width) + static_cast<size_t>(sx)) * 4u;
                                                    size_t dst = (static_cast<size_t>(y) * static_cast<size_t>(s.width) + static_cast<size_t>(x)) * 4u;
                                                    flipped[dst + 0] = out[src + 0];
                                                    flipped[dst + 1] = out[src + 1];
                                                    flipped[dst + 2] = out[src + 2];
                                                    flipped[dst + 3] = out[src + 3];
                                                }
                                            }
                                            (void)saveRgbaPng(path, flipped.asPointer(), s.width, s.height);
                                        }
                                        else
                                        {
                                            (void)saveRgbaPng(path, out.asPointer(), s.width, s.height);
                                        }
#endif
                                    }
                                }
                            }

                            ImGui::separator();

                            if (ImGui::menuItem((String(UI::Codicon::Trashcan) + " Delete")))
                            {
                                snapshots.removeAt(snapshots.begin() + i);
                                ImGui::endPopup();
                                ImGui::popID();
                                --i;
                                continue;
                            }

                            ImGui::endPopup();
                        }

                        // Paint the image into the space
                        ImDrawList* dl = ImGui::GetWindowDrawList();
                        ImVec2 uv0 = ImVec2(0, 0);
                        ImVec2 uv1 = ImVec2(1, 1);
                        if (mirrorred)
                        {
                            uv0.x = 1;
                            uv1.x = 0;
                        }
                        dl->AddImage(reinterpret_cast<void*>(static_cast<intptr_t>(s.textureId)), start, ImVec2(start.x + drawW, start.y + drawH), uv0, uv1);
                        if (selectedSnapshot == i)
                        {
                            ImVec4 accent = ThemeManager::get().getAccentColor();
                            ImU32 borderCol = ImGui::getColorU32(accent);
                            dl->AddRect(start, ImVec2(start.x + drawW, start.y + drawH), borderCol, 0.0f, 0, 2.0f);
                        }
                        ImVec2 posAfter = ImVec2(start.x + drawW, start.y);
                        // Rounded close button with X codicon overlay
                        float const btnDim = ImGui::GetFontSize() + 2.0f;
                        ImVec2 closePos = ImVec2(start.x + drawW - btnDim - 6.0f, start.y + 6.0f);
                        ImGui::setNextWindowPos(closePos, ImGui::Cond::Always, ImVec2(0, 0));
                        ImGui::setNextWindowBgAlpha(0.0f);

                        ImGui::WindowFlags windowFlags = ImGui::WindowFlags::NoDecoration |
                                                         ImGui::WindowFlags::NoSavedSettings |
                                                         ImGui::WindowFlags::NoMove |
                                                         ImGui::WindowFlags::AlwaysAutoResize |
                                                         ImGui::WindowFlags::NoNavFocus |
                                                         ImGui::WindowFlags::NoNav;
                        String closeWinName = String("##snap_close_") + StringUtilities::toString(i);
                        ImGui::pushStyleVar(ImGui::StyleVar::WindowBorderSize, 0.0f);
                        if (ImGui::begin(closeWinName, nullptr, windowFlags))
                        {
                            ImGui::pushStyleVar(ImGui::StyleVar::FrameRounding, btnDim * 0.5f);
                            ImGui::pushStyleVar(ImGui::StyleVar::FramePadding, ImVec2(0.0f, 0.0f));
                            ImGui::pushStyleVar(ImGui::StyleVar::ButtonTextAlign, ImVec2(0.5f, 0.5f));
                            ImGui::pushStyleVar(ImGui::StyleVar::FrameBorderSize, 0.0f);
                            ImGui::pushStyleColor(ImGui::Color::Button, ImVec4(0, 0, 0, 0.35f));
                            ImGui::pushStyleColor(ImGui::Color::ButtonHovered, ImVec4(0, 0, 0, 0.50f));
                            ImGui::pushStyleColor(ImGui::Color::ButtonActive, ImVec4(0, 0, 0, 0.65f));
                            ImGui::pushStyleColor(ImGui::Color::Text, ImVec4(1, 1, 1, 0.95f));

                            bool closeClicked = ImGui::button((String(UI::Codicon::X) + "##close"), ImVec2(btnDim, btnDim));

                            ImGui::popStyleColor(4);
                            ImGui::popStyleVar(4);

                            if (closeClicked)
                            {
                                ImGui::end();
                                ImGui::popStyleVar(); // WindowBorderSize
                                snapshots.removeAt(snapshots.begin() + i);
                                ImGui::popID();
                                --i;
                                continue;
                            }
                        }

                        ImGui::end();
                        ImGui::popStyleVar(); // WindowBorderSize
                        ImGui::setCursorScreenPos(posAfter);
                        ImGui::dummy(ImVec2(0.0f, 0.0f));
                        ImGui::sameLine();
                        ImGui::popID();
                    }

                    // Now that items are rendered, scroll to end if requested
                    if (scrollSnapshotsToEnd)
                    {
                        ImGui::SetScrollX(ImGui::GetScrollMaxX());
                        scrollSnapshotsToEnd = false;
                    }
                }

                ImGui::endChild();
            }
        }

        ImGui::endChild();
        ImGui::popStyleVar();
    }
}
