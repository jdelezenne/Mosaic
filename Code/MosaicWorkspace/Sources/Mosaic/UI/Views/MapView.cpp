#include "Mosaic/UI/Views/MapView.hpp"
#include "Mosaic/Core/MathUtilities.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Graphics/GraphicsUtilities.hpp"
#include "Mosaic/UI/Common.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace Mosaic
{
    static uint16_t rd16(Vector<uint8> const& d, size_t off)
    {
        return static_cast<uint16_t>(d[off] | (static_cast<uint16_t>(d[off + 1]) << 8));
    }
    static uint32 rd32(Vector<uint8> const& d, size_t off)
    {
        return static_cast<uint32>(d[off] | (static_cast<uint32>(d[off + 1]) << 8) | (static_cast<uint32>(d[off + 2]) << 16) | (static_cast<uint32>(d[off + 3]) << 24));
    }

    bool MapView::splitArchivePath(String const& path, String& outArchive, String& outEntry)
    {
        auto sep = path.findFirst("!/");
        if (sep == String::InvalidIndex)
            return false;
        outArchive = path.substring(0, sep);
        outEntry = path.substring(sep + 2);
        return !outArchive.isEmpty() && !outEntry.isEmpty();
    }

    bool MapView::initialize()
    {
        ensureWindowClass();
        return loadMap();
    }

    bool MapView::loadMap()
    {
        vertices.removeAll();
        linedefs.removeAll();
        sidedefs.removeAll();
        sectors.removeAll();
        things.removeAll();

        if (extensionService == nullptr)
        {
            return false;
        }
        String archive, entry;
        if (!splitArchivePath(documentPath, archive, entry))
        {
            return false;
        }
        Provider* base = extensionService->getProviderForFile(archive, "archive");
        auto* archiveProvider = dynamic_cast<ArchiveProvider*>(base);
        if (archiveProvider == nullptr)
        {
            return false;
        }

        if (!archiveProvider->openArchive(archive))
        {
            return false;
        }
        // Expect entry of the form MAP!<NAME>::VERTEXES or ::LINEDEFS etc.
        auto dbl = entry.findFirst("::");
        String mapRoot = entry;
        if (dbl != String::InvalidIndex)
        {
            mapRoot = entry.substring(0, dbl);
        }
        // Load vertices
        String vpath = mapRoot + "::VERTEXES";
        Vector<uint8> vdata = archiveProvider->readEntryData(vpath);
        if (!vdata.isEmpty() && (vdata.getCount() % 4 == 0))
        {
            size_t count = vdata.getCount() / 4;
            vertices.resize(count);

            for (size_t i = 0; i < count; ++i)
            {
                int16_t x = static_cast<int16_t>(rd16(vdata, i * 4 + 0));
                int16_t y = static_cast<int16_t>(rd16(vdata, i * 4 + 2));
                vertices[i] = Vertex{x, y};
            }
        }
        // Load linedefs
        String lpath = mapRoot + "::LINEDEFS";
        Vector<uint8> ldata = archiveProvider->readEntryData(lpath);
        if (!ldata.isEmpty() && (ldata.getCount() % 14 == 0))
        {
            size_t count = ldata.getCount() / 14;
            linedefs.resize(count);

            for (size_t i = 0; i < count; ++i)
            {
                size_t o = i * 14;
                Linedef ld{};
                ld.v1 = rd16(ldata, o + 0);
                ld.v2 = rd16(ldata, o + 2);
                ld.flags = rd16(ldata, o + 4);
                ld.special = rd16(ldata, o + 6);
                ld.tag = rd16(ldata, o + 8);
                ld.right = static_cast<int16_t>(rd16(ldata, o + 10));
                ld.left = static_cast<int16_t>(rd16(ldata, o + 12));
                linedefs[i] = ld;
            }
        }
        // Load SIDEDEFS
        String sdpath = mapRoot + "::SIDEDEFS";
        Vector<uint8> sd = archiveProvider->readEntryData(sdpath);
        if (!sd.isEmpty() && (sd.getCount() % 30 == 0))
        {
            size_t n = sd.getCount() / 30;
            sidedefs.resize(n);

            for (size_t i = 0; i < n; ++i)
            {
                size_t o = i * 30;
                Sidedef s{};
                s.xoff = static_cast<int16_t>(rd16(sd, o + 0));
                s.yoff = static_cast<int16_t>(rd16(sd, o + 2));
                auto readName = [&](size_t off)
                {
                    String t(reinterpret_cast<char const*>(&sd[off]), 8);
                    size_t z = t.findFirstOf('\0');

                    if (z != String::InvalidIndex)
                        t.resize(z);
                    size_t p = t.find_last_not_of(' ');

                    if (p != String::InvalidIndex)
                        t.resize(p + 1);
                    else
                        t.removeAll();
                    return t;
                };
                s.upper = readName(o + 4);
                s.lower = readName(o + 12);
                s.middle = readName(o + 20);
                s.sector = static_cast<int16_t>(rd16(sd, o + 28));
                sidedefs[i] = std::move(s);
            }
        }
        // Load SECTORS
        String scpath = mapRoot + "::SECTORS";
        Vector<uint8> sc = archiveProvider->readEntryData(scpath);
        if (!sc.isEmpty() && (sc.getCount() % 26 == 0))
        {
            size_t n = sc.getCount() / 26;
            sectors.resize(n);

            for (size_t i = 0; i < n; ++i)
            {
                size_t o = i * 26;
                Sector s{};
                s.floorHeight = static_cast<int16_t>(rd16(sc, o + 0));
                s.ceilingHeight = static_cast<int16_t>(rd16(sc, o + 2));
                auto readName = [&](size_t off)
                {
                    String t(reinterpret_cast<char const*>(&sc[off]), 8);
                    size_t z = t.findFirstOf('\0');

                    if (z != String::InvalidIndex)
                        t.resize(z);
                    size_t p = t.find_last_not_of(' ');

                    if (p != String::InvalidIndex)
                        t.resize(p + 1);
                    else
                        t.removeAll();
                    return t;
                };
                s.floorTex = readName(o + 4);
                s.ceilTex = readName(o + 12);
                s.light = static_cast<int16_t>(rd16(sc, o + 20));
                s.special = static_cast<int16_t>(rd16(sc, o + 22));
                s.tag = static_cast<int16_t>(rd16(sc, o + 24));
                sectors[i] = std::move(s);
            }
        }
        // Load THINGS
        String thpath = mapRoot + "::THINGS";
        Vector<uint8> th = archiveProvider->readEntryData(thpath);
        if (!th.isEmpty() && (th.getCount() % 10 == 0))
        {
            size_t n = th.getCount() / 10;
            things.resize(n);

            for (size_t i = 0; i < n; ++i)
            {
                size_t o = i * 10;
                Thing t{};
                t.x = static_cast<int16_t>(rd16(th, o + 0));
                t.y = static_cast<int16_t>(rd16(th, o + 2));
                t.angle = static_cast<int16_t>(rd16(th, o + 4));
                t.type = static_cast<int16_t>(rd16(th, o + 6));
                t.flags = static_cast<int16_t>(rd16(th, o + 8));
                things[i] = std::move(t);
            }
        }
        // Ensure palette for flats
        ensurePalette(archiveProvider);
        // Mark 3D geometry as needing rebuild
        geometry3DDirty = true;
        return !vertices.isEmpty() && !linedefs.isEmpty();
    }

    void MapView::render()
    {
        // Top toolbar with dock view toggles
        renderVisibilityToolBar();
        // Dockspace occupies remaining area
        setupDockspace();
        renderScenePanel();
        renderDetailsPanel();
        // Center tabs: 2D and 3D
        if (show2DTab)
        {
            ImGui::setNextWindowClass(&windowClass);
            ImGui::setNextWindowDockID(centerDockId, ImGui::Cond::FirstUseEver);
            if (requestFocus2D)
                ImGui::setNextWindowFocus();
            String const winName = String("") + "🗺 2D###" + getId() + ":2d";
            if (ImGui::begin(winName, &show2DTab, ImGui::WindowFlags::NoCollapse | ImGui::WindowFlags::NoScrollbar | ImGui::WindowFlags::NoScrollWithMouse))
            {
                renderToolbar();
                render2DView();
            }
            ImGui::end();
            requestFocus2D = false;
        }

        if (show3DTab)
        {
            ImGui::setNextWindowClass(&windowClass);
            ImGui::setNextWindowDockID(centerDockId, ImGui::Cond::FirstUseEver);
            if (requestFocus3D)
                ImGui::setNextWindowFocus();
            String const winName = String("") + "🧱 3D###" + getId() + ":3d";
            if (ImGui::begin(winName, &show3DTab, ImGui::WindowFlags::NoCollapse | ImGui::WindowFlags::NoScrollbar | ImGui::WindowFlags::NoScrollWithMouse))
            {
                render3DToolBar();
                render3DView();
            }
            ImGui::end();
            requestFocus3D = false;
        }
    }

    void MapView::ensureWindowClass()
    {
        if (windowClassInitialized)
            return;
        windowClass.ClassId = ImGui::getID((getId() + String("_MapViewWindowClass")));
        windowClass.DockingAllowUnclassed = false;
        windowClassInitialized = true;
    }

    void MapView::setupDockspace()
    {
        ImGui::pushStyleVar(ImGui::StyleVar::WindowPadding, ImVec2(0, 0));
        ImGui::beginChild("MapViewDockHost", ImVec2(0, 0), ImGui::ChildFlags::None, ImGui::WindowFlags::NoMove | ImGui::WindowFlags::NoScrollbar | ImGui::WindowFlags::NoScrollWithMouse);
        ImGui::popStyleVar();

        if (!dockingInitialized)
        {
            dockSpaceId = ImGui::getID((getId() + String("_DockSpace")));
            ImGui::DockBuilderRemoveNode(dockSpaceId);
            ImGui::DockBuilderAddNode(dockSpaceId, ImGuiDockNodeFlags_NoDockingOverOther | ImGuiDockNodeFlags_NoDockingOverMe);
            ImGui::DockBuilderSetNodeSize(dockSpaceId, ImGui::getContentSize());

            ImGuiID remaining = dockSpaceId;
            leftDockId = ImGui::DockBuilderSplitNode(remaining, ImGuiDir_Left, 0.25f, nullptr, &remaining);
            rightDockId = ImGui::DockBuilderSplitNode(remaining, ImGuiDir_Right, 0.25f, nullptr, &remaining);
            centerDockId = remaining;

            ImGui::DockBuilderFinish(dockSpaceId);
            dockingInitialized = true;
        }
        ImGui::DockSpace(dockSpaceId, ImVec2(0, 0), ImGuiDockNodeFlags_NoDockingInCentralNode, &windowClass);
        ImGui::endChild();
    }

    void MapView::renderVisibilityToolBar()
    {
        if (ImGui::beginChild("MapVisibilityToolBar", ImVec2(0, 28), ImGui::ChildFlags::FrameStyle, ImGui::WindowFlags::NoScrollbar))
        {
            ImGui::text("Views:");
            ImGui::sameLine();
            auto toggleButton = [&](char const* label, bool& value)
            {
                bool wasOn = value;
                ImVec4 on = ImGui::getStyleColorVec4(ImGui::Color::ButtonActive);
                ImVec4 onH = ImGui::getStyleColorVec4(ImGui::Color::ButtonHovered);
                ImVec4 onB = ImGui::getStyleColorVec4(ImGui::Color::Button);
                if (wasOn)
                {
                    ImGui::pushStyleColor(ImGui::Color::Button, onB);
                    ImGui::pushStyleColor(ImGui::Color::ButtonHovered, onH);
                    ImGui::pushStyleColor(ImGui::Color::ButtonActive, on);
                }
                if (ImGui::button(label))
                    value = !value;
                if (wasOn)
                {
                    ImGui::popStyleColor(3);
                }
            };
            toggleButton("🧭 Scene", showScenePanel);
            ImGui::sameLine();
            toggleButton("📰 Details", showDetailsPanel);
            ImGui::sameLine();
            toggleButton("🗺 2D", show2DTab);
            ImGui::sameLine();
            toggleButton("🧱 3D", show3DTab);
        }
        ImGui::endChild();
    }

    void MapView::renderToolbar()
    {
        if (ImGui::beginChild("MapToolBar", ImVec2(0, 36), ImGui::ChildFlags::FrameStyle))
        {
            ImGui::text("Zoom:");
            ImGui::sameLine();
            ImGui::setNextItemWidth(200);
            ImGui::SliderFloat("##zoom", &zoom, 0.05f, 10.0f, "%.2fx");
            ImGui::sameLine();
            if (ImGui::button("Reset"))
            {
                zoom = 1.0f;
                pan = ImVec2(0, 0);
                autoFitApplied = false;
                autoFit3DApplied = false;
            }
            ImGui::sameLine();
            if (ImGui::button("Fit"))
            {
                autoFitApplied = false;   /* recompute next frame */
                autoFit3DApplied = false; /* recompute next frame */
            }
            ImGui::sameLine();
            ImGui::text("Fill:");
            ImGui::sameLine();
            bool fmNone = (fillMode == FillMode::None);
            bool fmFloor = (fillMode == FillMode::Floor);
            bool fmCeil = (fillMode == FillMode::Ceiling);
            if (ImGui::RadioButton("None", fmNone))
                fillMode = FillMode::None;
            ImGui::sameLine();
            if (ImGui::RadioButton("Floor", fmFloor))
                fillMode = FillMode::Floor;
            ImGui::sameLine();
            if (ImGui::RadioButton("Ceiling", fmCeil))
                fillMode = FillMode::Ceiling;
        }
        ImGui::endChild();
    }

    void MapView::render3DToolBar()
    {
        if (ImGui::beginChild("Map3DToolBar", ImVec2(0, 72), ImGui::ChildFlags::FrameStyle))
        {
            // Row 1: Camera and View Controls
            if (ImGui::beginTable("##toolbar1", 8, ImGui::TableFlags::SizingFixedFit))
            {
                ImGui::TableNextColumn();
                ImGui::text("Camera:");
                ImGui::TableNextColumn();
                if (ImGui::RadioButton("Turntable", cameraMode == CameraMode::Turntable))
                {
                    cameraMode = CameraMode::Turntable;
                }
                ImGui::TableNextColumn();
                if (ImGui::RadioButton("Fly", cameraMode == CameraMode::Fly))
                {
                    cameraMode = CameraMode::Fly;
                    // Initialize fly camera to turntable position
                    float cosY = std::cos(cameraYaw), sinY = std::sin(cameraYaw);
                    float cosP = std::cos(cameraPitch), sinP = std::sin(cameraPitch);
                    cameraX = cameraDistance * cosP * cosY;
                    cameraY = cameraDistance * sinP;
                    cameraZ = cameraDistance * cosP * sinY;
                }

                ImGui::TableNextColumn();
                ImGui::text("│ View:");
                ImGui::TableNextColumn();
                if (ImGui::RadioButton("Colors", viewMode == ViewMode::Colors))
                {
                    viewMode = ViewMode::Colors;
                    geometry3DDirty = true; // Rebuild geometry for different mode
                }
                ImGui::TableNextColumn();
                if (ImGui::RadioButton("Texture", viewMode == ViewMode::Texture))
                {
                    viewMode = ViewMode::Texture;
                    geometry3DDirty = true;
                }
                ImGui::TableNextColumn();
                if (ImGui::RadioButton("Lines", viewMode == ViewMode::LineOverlay))
                {
                    viewMode = ViewMode::LineOverlay;
                    geometry3DDirty = true;
                }

                ImGui::TableNextColumn();
                ImGui::text("│");
                if (ImGui::button("🏠 Reset"))
                {
                    cameraYaw = 0.6f;
                    cameraPitch = 0.6f;
                    cameraDistance = 1024.0f;
                    cameraFovYDegrees = 60.0f;
                    cameraX = cameraY = cameraZ = 0.0f;
                    autoFit3DApplied = false;
                }
                ImGui::endTable();
            }

            // Row 2: Rendering Options and Controls
            if (ImGui::beginTable("##toolbar2", 10, ImGui::TableFlags::SizingFixedFit))
            {
                ImGui::TableNextColumn();
                ImGui::text("FOV:");
                ImGui::TableNextColumn();
                ImGui::setNextItemWidth(80);
                ImGui::SliderFloat("##fov", &cameraFovYDegrees, 30.0f, 120.0f, "%.0f°");

                ImGui::TableNextColumn();
                ImGui::text("│");
                ImGui::TableNextColumn();
                ImGui::checkbox("Grid", &showGrid3D);
                ImGui::TableNextColumn();
                ImGui::checkbox("Wireframe", &showWireframe);
                ImGui::TableNextColumn();
                ImGui::checkbox("Lighting", &enableLighting);

                if (viewMode == ViewMode::LineOverlay)
                {
                    ImGui::TableNextColumn();
                    ImGui::text("Opacity:");
                    ImGui::TableNextColumn();
                    ImGui::setNextItemWidth(100);
                    ImGui::SliderFloat("##lineAlpha", &lineOverlayAlpha, 0.1f, 1.0f, "%.1f");
                }

                ImGui::TableNextColumn();
                ImGui::text("│");
                ImGui::TableNextColumn();
                if (ImGui::button("🔄 Fit"))
                {
                    autoFit3DApplied = false; // Trigger auto-fit
                }

                ImGui::endTable();
            }
        }
        ImGui::endChild();
    }

    void MapView::render2DView()
    {
        if (ImGui::beginChild("MapCanvas2D", ImVec2(0, 0), ImGui::ChildFlags::None, ImGui::WindowFlags::NoScrollWithMouse))
        {
            ImVec2 origin = ImGui::GetCursorScreenPos();
            ImVec2 size = ImGui::getContentSize();
            ImVec2 canvasMin = origin;
            (void)canvasMin;

            // Auto fit first render or after pressing Fit
            if (!autoFitApplied && !vertices.isEmpty())
            {
                int minx = vertices[0].x, maxx = vertices[0].x, miny = vertices[0].y, maxy = vertices[0].y;
                for (auto const& v : vertices)
                {
                    minx = std::min(minx, (int)v.x);
                    maxx = std::max(maxx, (int)v.x);
                    miny = std::min(miny, (int)v.y);
                    maxy = std::max(maxy, (int)v.y);
                }
                float mapW = static_cast<float>(maxx - minx);
                float mapH = static_cast<float>(maxy - miny);
                float pad = 32.0f;
                float zx = (size.x - pad) / std::max(1.0f, mapW);
                float zy = (size.y - pad) / std::max(1.0f, mapH);
                zoom = std::max(0.02f, std::min(zx, zy));
                pan = ImVec2(0, 0);
                autoFitApplied = true;
            }

            // GL render: base lines into an offscreen FBO, then present as Image
            ensureGL();
            ensureRenderTarget(static_cast<int>(size.x), static_cast<int>(size.y));
            // Clear once at start of frame
            {
                glBindFramebuffer(GL_FRAMEBUFFER, fbo);
                glViewport(0, 0, (int)size.x, (int)size.y);
                glDisable(GL_DEPTH_TEST);
                glClearColor(0.08f, 0.08f, 0.08f, 1.0f);
                glClear(GL_COLOR_BUFFER_BIT);
                glBindFramebuffer(GL_FRAMEBUFFER, 0);
            }
            // Order: flats (optional) then overlays in correct Z order to avoid fighting
            if (fillMode != FillMode::None)
                renderSectorFlatsToFBO(static_cast<int>(size.x), static_cast<int>(size.y));
            renderBaseLinesToFBO(static_cast<int>(size.x), static_cast<int>(size.y));
            renderVerticesToFBO(static_cast<int>(size.x), static_cast<int>(size.y));
            renderThingsToFBO(static_cast<int>(size.x), static_cast<int>(size.y));
            renderHighlightsToFBO(static_cast<int>(size.x), static_cast<int>(size.y));
            // Present
            ImGui::setCursorScreenPos(canvasMin);
            ImGui::Image(reinterpret_cast<void*>(static_cast<intptr_t>(colorTex)), size);

            // Input: pan with middle mouse, zoom with mouse wheel
            ImGuiIO& io = ImGui::GetIO();
            if (ImGui::isWindowHovered())
            {
                if (ImGui::isMouseDragging(ImGui::MouseButton::Middle))
                {
                    ImVec2 delta = io.MouseDelta;
                    pan.x += delta.x;
                    pan.y += delta.y;
                }
                float wheel = io.MouseWheel;
                if (wheel != 0.0f)
                {
                    float const zoomFactor = (wheel > 0) ? 1.1f : 0.9f;
                    zoom = std::clamp(zoom * zoomFactor, 0.02f, 50.0f);
                }
            }

            // Hover + selection on click
            hoveredVertex = pickVertexAt(io.MousePos, canvasMin, size);
            hoveredLinedef = pickLinedefAt(io.MousePos, canvasMin, size);
            hoveredThing = pickThingAt(io.MousePos, canvasMin, size);
            if (ImGui::isWindowHovered() && ImGui::isMouseClicked(ImGui::MouseButton::Left))
            {
                if (hoveredThing >= 0)
                {
                    selectedVertices.removeAll();
                    selectedLinedefs.removeAll();
                    selectedSidedefs.removeAll();
                    selectedSectors.removeAll();
                    selectedThings.removeAll();
                    selectedThings.append(hoveredThing);
                }
                else if (hoveredVertex >= 0)
                {
                    // Mutually exclusive selection: clear others
                    selectedLinedefs.removeAll();
                    selectedSidedefs.removeAll();
                    selectedSectors.removeAll();
                    selectedThings.removeAll();
                    selectedVertices.removeAll();
                    selectedVertices.append(hoveredVertex);
                }
                else if (hoveredLinedef >= 0)
                {
                    selectedVertices.removeAll();
                    selectedSidedefs.removeAll();
                    selectedSectors.removeAll();
                    selectedThings.removeAll();
                    selectedLinedefs.removeAll();
                    selectedLinedefs.append(hoveredLinedef);
                }
                else if (!(io.KeyCtrl || io.KeySuper))
                {
                    selectedLinedefs.removeAll();
                    selectedVertices.removeAll();
                    selectedSidedefs.removeAll();
                    selectedSectors.removeAll();
                    selectedThings.removeAll();
                }
            }
        }
        ImGui::endChild();
    }

    void MapView::renderHighlightsToFBO(int width, int height)
    {
        if (!vao)
            ensureBuffers();
        if (!shaderProgram || !shaderProgramNdc)
        {
            createShader();
            createNdcShader();
        }

        if (vertices.isEmpty() || linedefs.isEmpty())
            return;

        // Prepare transform
        int minx = vertices[0].x, maxx = vertices[0].x, miny = vertices[0].y, maxy = vertices[0].y;
        for (auto const& v : vertices)
        {
            minx = std::min<int>(minx, v.x);
            maxx = std::max<int>(maxx, v.x);
            miny = std::min<int>(miny, v.y);
            maxy = std::max<int>(maxy, v.y);
        }
        float cx = (minx + maxx) * 0.5f;
        float cy = (miny + maxy) * 0.5f;
        float sx = zoom * 2.0f / static_cast<float>(width);
        float sy = zoom * 2.0f / static_cast<float>(height);
        float px = (pan.x) * 2.0f / static_cast<float>(width);
        float py = (pan.y) * 2.0f / static_cast<float>(height);
        float mvp[9] = {
            sx, 0, (-cx * sx) + px, 0, -sy, (cy * sy) + py, 0, 0, 1};
        (void)mvp; // Suppress unused warning

        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glViewport(0, 0, width, height);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        // Draw selected as quads in NDC using the same centering math in shaderProgram
        auto drawThickLine = [&](Vertex const& a, Vertex const& b, float pxThickness, float r, float g, float bcol)
        {
            glUseProgram(shaderProgram);
            GLint locCenter = glGetUniformLocation(shaderProgram, "uCenter");
            GLint locPan = glGetUniformLocation(shaderProgram, "uPan");
            GLint locViewport = glGetUniformLocation(shaderProgram, "uViewport");
            GLint locZoom = glGetUniformLocation(shaderProgram, "uZoom");
            GLint locColor = glGetUniformLocation(shaderProgram, "uColor");
            glUniform2f(locCenter, cx, cy);
            glUniform2f(locPan, pan.x, pan.y);
            glUniform2f(locViewport, static_cast<float>(width), static_cast<float>(height));
            glUniform1f(locZoom, zoom);
            glUniform4f(locColor, r, g, bcol, 1.0f);

            // Build a small quad around the segment in world space then rely on VS to project
            // Compute NDC thickness in world units: convert px -> world via inverse zoom
            float tWorld = pxThickness / zoom;
            // Compute orthonormal in world space
            float dx = static_cast<float>(b.x - a.x);
            float dy = static_cast<float>(b.y - a.y);
            float len = std::sqrt(dx * dx + dy * dy);
            if (len <= 0.0f)
                return;
            float nx = -dy / len;
            float ny = dx / len;
            // Quad vertices in world coordinates
            float quad[] = {
                a.x + nx * tWorld,
                a.y + ny * tWorld,
                b.x + nx * tWorld,
                b.y + ny * tWorld,
                b.x - nx * tWorld,
                b.y - ny * tWorld,
                a.x - nx * tWorld,
                a.y - ny * tWorld,
            };
            GLuint vao2 = 0, vbo2 = 0;
            glGenVertexArrays(1, &vao2);
            glGenBuffers(1, &vbo2);
            glBindVertexArray(vao2);
            glBindBuffer(GL_ARRAY_BUFFER, vbo2);
            glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STREAM_DRAW);
            glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
            glEnableVertexAttribArray(0);
            glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
            glBindVertexArray(0);
            glDeleteVertexArrays(1, &vao2);
            glDeleteBuffers(1, &vbo2);
        };

        for (int i : selectedLinedefs)
        {
            if (i < 0 || i >= static_cast<int>(linedefs.getCount()))
                continue;
            auto const& ld = linedefs[static_cast<size_t>(i)];
            drawThickLine(vertices[ld.v1], vertices[ld.v2], 2.5f, 0.25f, 0.78f, 1.0f);
        }
        // Sector highlight: outline using linedefs whose sidedef sector matches
        if (!selectedSectors.isEmpty() && !sidedefs.isEmpty())
        {
            int si = selectedSectors[0];
            if (si >= 0 && si < static_cast<int>(sectors.getCount()))
            {
                for (auto const& ld : linedefs)
                {
                    bool belongs = false;

                    if (ld.right >= 0 && ld.right < static_cast<int>(sidedefs.getCount()))
                        belongs = belongs || (sidedefs[static_cast<size_t>(ld.right)].sector == si);

                    if (ld.left >= 0 && ld.left < static_cast<int>(sidedefs.getCount()))
                        belongs = belongs || (sidedefs[static_cast<size_t>(ld.left)].sector == si);

                    if (belongs)
                        drawThickLine(vertices[ld.v1], vertices[ld.v2], 2.5f, 0.25f, 0.78f, 1.0f);
                }
            }
        }

        if (hoveredLinedef >= 0 && hoveredLinedef < static_cast<int>(linedefs.getCount()))
        {
            auto const& ld = linedefs[static_cast<size_t>(hoveredLinedef)];
            drawThickLine(vertices[ld.v1], vertices[ld.v2], 2.0f, 1.0f, 0.85f, 0.25f);
        }
        glDisable(GL_BLEND);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    void MapView::renderVerticesToFBO(int width, int height)
    {
        if (!shaderProgram)
        {
            createShader();
        }

        if (vertices.isEmpty())
            return;
        // Compute bounds and uniforms
        int minx = vertices[0].x, maxx = vertices[0].x, miny = vertices[0].y, maxy = vertices[0].y;
        for (auto const& v : vertices)
        {
            minx = std::min<int>(minx, v.x);
            maxx = std::max<int>(maxx, v.x);
            miny = std::min<int>(miny, v.y);
            maxy = std::max<int>(maxy, v.y);
        }
        float cx = (minx + maxx) * 0.5f;
        float cy = (miny + maxy) * 0.5f;

        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glViewport(0, 0, width, height);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(shaderProgram);
        GLint locCenter = glGetUniformLocation(shaderProgram, "uCenter");
        GLint locPan = glGetUniformLocation(shaderProgram, "uPan");
        GLint locViewport = glGetUniformLocation(shaderProgram, "uViewport");
        GLint locZoom = glGetUniformLocation(shaderProgram, "uZoom");
        GLint locC = glGetUniformLocation(shaderProgram, "uColor");
        glUniform2f(locCenter, cx, cy);
        glUniform2f(locPan, pan.x, pan.y);
        glUniform2f(locViewport, static_cast<float>(width), static_cast<float>(height));
        glUniform1f(locZoom, zoom);

        // Draw small quads (2-3 px) at each vertex with highlight when selected (scale with zoom)
        auto drawDot = [&](Vertex const& v, bool selected)
        {
            float basePx = selected ? 3.0f : 2.0f;
            float minPx = selected ? 2.0f : 1.5f;
            float px = std::max(minPx, basePx * std::sqrt(zoom)); // shrink when zooming out
            float tWorld = px / zoom;                             // thickness in world units
            float quad[] = {
                v.x - tWorld,
                v.y - tWorld,
                v.x + tWorld,
                v.y - tWorld,
                v.x + tWorld,
                v.y + tWorld,
                v.x - tWorld,
                v.y + tWorld,
            };
            float r = selected ? 1.0f : 0.9f;
            float g = selected ? 0.4f : 0.9f;
            float b = selected ? 0.1f : 0.2f;
            glUniform4f(locC, r, g, b, 1.0f);
            GLuint vao2 = 0, vbo2 = 0;
            glGenVertexArrays(1, &vao2);
            glGenBuffers(1, &vbo2);
            glBindVertexArray(vao2);
            glBindBuffer(GL_ARRAY_BUFFER, vbo2);
            glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STREAM_DRAW);
            glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
            glEnableVertexAttribArray(0);
            glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
            glBindVertexArray(0);
            glDeleteVertexArrays(1, &vao2);
            glDeleteBuffers(1, &vbo2);
        };

        // Base (non-selected) first
        for (size_t i = 0; i < vertices.getCount(); ++i)
        {
            if (std::find(selectedVertices.begin(), selectedVertices.end(), static_cast<int>(i)) != selectedVertices.end())
                continue;
            drawDot(vertices[i], false);
        }
        // Selected on top
        for (int idx : selectedVertices)
        {
            if (idx >= 0 && idx < static_cast<int>(vertices.getCount()))
                drawDot(vertices[static_cast<size_t>(idx)], true);
        }
        glDisable(GL_BLEND);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    void MapView::renderThingsToFBO(int width, int height)
    {
        if (!shaderProgram)
        {
            createShader();
        }

        if (things.isEmpty())
            return;
        // Compute bounds
        int minx = vertices.isEmpty() ? 0 : vertices[0].x, maxx = minx, miny = vertices.isEmpty() ? 0 : vertices[0].y, maxy = miny;
        if (!vertices.isEmpty())
        {
            for (auto const& v : vertices)
            {
                minx = std::min<int>(minx, v.x);
                maxx = std::max<int>(maxx, v.x);
                miny = std::min<int>(miny, v.y);
                maxy = std::max<int>(maxy, v.y);
            }
        }
        float cx = (minx + maxx) * 0.5f;
        float cy = (miny + maxy) * 0.5f;

        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glViewport(0, 0, width, height);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(shaderProgram);
        GLint locCenter = glGetUniformLocation(shaderProgram, "uCenter");
        GLint locPan = glGetUniformLocation(shaderProgram, "uPan");
        GLint locViewport = glGetUniformLocation(shaderProgram, "uViewport");
        GLint locZoom = glGetUniformLocation(shaderProgram, "uZoom");
        GLint locC = glGetUniformLocation(shaderProgram, "uColor");
        glUniform2f(locCenter, cx, cy);
        glUniform2f(locPan, pan.x, pan.y);
        glUniform2f(locViewport, static_cast<float>(width), static_cast<float>(height));
        glUniform1f(locZoom, zoom);

        auto drawThing = [&](Thing const& t, bool selected)
        {
            float sizePx = selected ? 8.0f : 6.0f;
            float sWorld = sizePx / zoom;
            float half = sWorld * 0.5f;
            // Draw as rotated triangle pointing at angle
            float rad = Mosaic::MathUtilities::DegreesToRadians(static_cast<float>(t.angle));
            float cs = std::cos(rad), sn = std::sin(rad);
            // Triangle in local space
            ImVec2 p0(t.x + cs * half, t.y + sn * half);
            ImVec2 p1(t.x - sn * half, t.y + cs * half);
            ImVec2 p2(t.x + sn * half, t.y - cs * half);
            float quad[] = {p0.x, p0.y, p1.x, p1.y, p2.x, p2.y};
            float r = selected ? 1.0f : 0.95f;
            float g = selected ? 0.2f : 0.4f;
            float b = selected ? 0.2f : 0.8f;
            glUniform4f(locC, r, g, b, 1.0f);
            GLuint vao2 = 0, vbo2 = 0;
            glGenVertexArrays(1, &vao2);
            glGenBuffers(1, &vbo2);
            glBindVertexArray(vao2);
            glBindBuffer(GL_ARRAY_BUFFER, vbo2);
            glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STREAM_DRAW);
            glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
            glEnableVertexAttribArray(0);
            glDrawArrays(GL_TRIANGLES, 0, 3);
            glBindVertexArray(0);
            glDeleteVertexArrays(1, &vao2);
            glDeleteBuffers(1, &vbo2);
        };
        auto drawThingHalo = [&](Thing const& t)
        {
            // Cyan translucent halo around the thing for emphasis
            float radiusPx = 12.0f;
            float rWorld = radiusPx / zoom;
            const int segments = 32;
            Vector<float> fan;
            fan.reserve((segments + 2) * 2);
            // Center
            fan.append(static_cast<float>(t.x));
            fan.append(static_cast<float>(t.y));

            for (int i = 0; i <= segments; ++i)
            {
                float a = (static_cast<float>(i) / segments) * Mosaic::MathUtilities::Tau;
                float cx2 = static_cast<float>(t.x) + std::cos(a) * rWorld;
                float cy2 = static_cast<float>(t.y) + std::sin(a) * rWorld;
                fan.append(cx2);
                fan.append(cy2);
            }
            glUniform4f(locC, 0.25f, 0.78f, 1.0f, 0.25f);
            GLuint vao2 = 0, vbo2 = 0;
            glGenVertexArrays(1, &vao2);
            glGenBuffers(1, &vbo2);
            glBindVertexArray(vao2);
            glBindBuffer(GL_ARRAY_BUFFER, vbo2);
            glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(fan.getCount() * sizeof(float)), fan, GL_STREAM_DRAW);
            glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
            glEnableVertexAttribArray(0);
            glDrawArrays(GL_TRIANGLE_FAN, 0, static_cast<GLsizei>(fan.getCount() / 2));
            glBindVertexArray(0);
            glDeleteVertexArrays(1, &vao2);
            glDeleteBuffers(1, &vbo2);
        };
        // Non-selected
        for (size_t i = 0; i < things.getCount(); ++i)
        {
            if (std::find(selectedThings.begin(), selectedThings.end(), static_cast<int>(i)) != selectedThings.end())
                continue;
            drawThing(things[i], false);
        }
        // Selected
        for (int idx : selectedThings)
        {
            if (idx >= 0 && idx < static_cast<int>(things.getCount()))
            {
                drawThingHalo(things[static_cast<size_t>(idx)]);
                drawThing(things[static_cast<size_t>(idx)], true);
            }
        }
        glDisable(GL_BLEND);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    void MapView::ensureGL()
    {
        if (glReady)
            return;
        createShader();
        createTextureShader();
        createShader3D();
        ensureBuffers();
        ensure3DBuffers();
        glReady = true;
    }

    void MapView::destroyGL()
    {
        if (colorTex)
        {
            GLuint t = colorTex;
            glDeleteTextures(1, &t);
            colorTex = 0;
        }

        if (fbo)
        {
            GLuint f = fbo;
            glDeleteFramebuffers(1, &f);
            fbo = 0;
        }
        // removed ebo usage
        if (vbo)
        {
            GLuint b = vbo;
            glDeleteBuffers(1, &b);
            vbo = 0;
        }

        if (vao)
        {
            GLuint a = vao;
            glDeleteVertexArrays(1, &a);
            vao = 0;
        }

        if (shaderProgram)
        {
            GLuint p = shaderProgram;
            glDeleteProgram(p);
            shaderProgram = 0;
        }
        // Clean up 3D resources
        if (shaderProgram3D)
        {
            glDeleteProgram(shaderProgram3D);
            shaderProgram3D = 0;
        }

        if (vao3D)
        {
            glDeleteVertexArrays(1, &vao3D);
            vao3D = 0;
        }

        if (vbo3D)
        {
            glDeleteBuffers(1, &vbo3D);
            vbo3D = 0;
        }

        if (ebo3D)
        {
            glDeleteBuffers(1, &ebo3D);
            ebo3D = 0;
        }

        if (paletteLUT)
        {
            glDeleteTextures(1, &paletteLUT);
            paletteLUT = 0;
        }
        // Clean up cached textures
        for (auto& pair : flatNameToTexture)
        {
            if (pair.second)
                glDeleteTextures(1, &pair.second);
        }
        for (auto& pair : wallNameToTexture)
        {
            if (pair.second)
                glDeleteTextures(1, &pair.second);
        }
        flatNameToTexture.removeAll();
        wallNameToTexture.removeAll();
        glReady = false;
    }

    bool MapView::createShader()
    {
        if (shaderProgram)
            return true;
        char const* vs = R"GLSL(
            #version 330
            layout(location=0) in vec2 aPos;
            uniform vec2 uCenter;
            uniform vec2 uPan;      // pixels
            uniform vec2 uViewport; // pixels (width,height)
            uniform float uZoom;    // pixels per world unit
            void main(){
                float sx = 2.0 * uZoom / uViewport.x;
                float sy = 2.0 * uZoom / uViewport.y;
                float x = (aPos.x - uCenter.x) * sx + 2.0 * uPan.x / uViewport.x;
                float y = (uCenter.y - aPos.y) * sy + 2.0 * uPan.y / uViewport.y;
                gl_Position = vec4(x, y, 0.0, 1.0);
            }
        )GLSL";
        char const* fs = R"GLSL(
            #version 330
            uniform vec4 uColor;
            out vec4 FragColor;
            void main(){ FragColor = uColor; }
        )GLSL";
        shaderProgram = Graphics::ShaderUtilities::createProgram(vs, fs);
        return true;
    }

    bool MapView::createNdcShader()
    {
        if (shaderProgramNdc)
            return true;
        char const* vs = R"GLSL(
            #version 330
            layout(location=0) in vec2 aPos;
            void main(){ gl_Position = vec4(aPos, 0.0, 1.0); }
        )GLSL";
        char const* fs = R"GLSL(
            #version 330
            uniform vec4 uColor;
            out vec4 FragColor;
            void main(){ FragColor = uColor; }
        )GLSL";
        shaderProgramNdc = Graphics::ShaderUtilities::createProgram(vs, fs);
        return true;
    }

    bool MapView::createTextureShader()
    {
        if (shaderProgramTex)
            return true;
        char const* vs = R"GLSL(
            #version 330
            layout(location=0) in vec2 aPos;
            layout(location=1) in vec2 aUV;
            out vec2 vUV;
            uniform vec2 uCenter;
            uniform vec2 uPan;
            uniform vec2 uViewport;
            uniform float uZoom;
            void main(){
                float sx = 2.0 * uZoom / uViewport.x;
                float sy = 2.0 * uZoom / uViewport.y;
                float x = (aPos.x - uCenter.x) * sx + 2.0 * uPan.x / uViewport.x;
                float y = (uCenter.y - aPos.y) * sy + 2.0 * uPan.y / uViewport.y;
                gl_Position = vec4(x, y, 0.0, 1.0);
                vUV = aUV;
            }
        )GLSL";
        char const* fs = R"GLSL(
            #version 330
            in vec2 vUV;
            uniform sampler2D uTex;
            out vec4 FragColor;
            void main(){ FragColor = texture(uTex, vUV); }
        )GLSL";
        shaderProgramTex = Graphics::ShaderUtilities::createProgram(vs, fs);
        return true;
    }

    bool MapView::createShader3D()
    {
        if (shaderProgram3D)
            return true;

        // Advanced shader with texture support for Doom rendering
        const char* vs = R"GLSL(
             #version 330 core
             uniform mat4 uMVP;
             uniform int uUseVtxCol;
             uniform vec4 uSolidCol;
             layout(location=0) in vec3 aPos;
             layout(location=1) in vec3 aCol;
             layout(location=2) in vec3 aNor;
             layout(location=3) in vec2 aUV;
             out vec3 vPos;
             out vec3 vNor;
             out vec3 vCol;
             out vec2 vUV;
             void main() {
                 gl_Position = uMVP * vec4(aPos, 1.0);
                 vPos = aPos;
                 vNor = aNor;
                 vCol = (uUseVtxCol != 0) ? aCol : uSolidCol.rgb;
                 vUV = aUV;
             }
         )GLSL";

        const char* fs = R"GLSL(
             #version 330 core
             uniform int uLit;
             uniform int uUseTex;
             uniform vec3 uLightDir;
             uniform sampler2D uTexture;
             uniform sampler2D uPaletteLUT;
             uniform int uPaletteMode;
             in vec3 vPos;
             in vec3 vNor;
             in vec3 vCol;
             in vec2 vUV;
             out vec4 FragColor;
             void main() {
                 vec3 col = vCol;
                 
                 // Apply Doom texture if enabled
                 if (uUseTex != 0) {
                     if (uPaletteMode != 0) {
                         // Doom palette mode: texture holds indices, LUT holds colors
                         float palIndex = texture(uTexture, vUV).r;
                         vec3 texCol = texture(uPaletteLUT, vec2(palIndex, 0.5)).rgb;
                         col = mix(col, texCol, 0.9);
                     } else {
                         // Direct RGB texture
                         vec3 texCol = texture(uTexture, vUV).rgb;
                         col = mix(col, texCol, 0.9);
                     }
                 }
                 
                 // Apply lighting
                 if (uLit != 0) {
                     float ndl = max(0.0, dot(normalize(vNor), -normalize(uLightDir)));
                     float amb = 0.3;
                     col *= (amb + ndl * 0.7);
                 }
                 FragColor = vec4(col, 1.0);
             }
         )GLSL";

        shaderProgram3D = Graphics::ShaderUtilities::createProgram(vs, fs);
        return true;
    }

    void MapView::ensure3DBuffers()
    {
        if (!vao3D)
        {
            glGenVertexArrays(1, &vao3D);
            glGenBuffers(1, &vbo3D);
            glGenBuffers(1, &ebo3D);
        }
    }

    void MapView::update3DGeometry()
    {
        if (!geometry3DDirty)
            return;

        ensure3DBuffers();

        // Build comprehensive 3D geometry based on view mode
        Vector<float> vertices; // pos(3) + normal(3) + color(3) + uv(2) = 11 floats per vertex
        Vector<uint32> indices;
        uint32 vertIdx = 0;

        const float GZDOOM_SCALE = 1.0f / 65536.0f;

        // Build sector floors and ceilings first
        for (size_t secIdx = 0; secIdx < sectors.getCount(); ++secIdx)
        {
            const Sector& sec = sectors[secIdx];
            float y0_scaled = sec.floorHeight * GZDOOM_SCALE;   // Floor
            float y1_scaled = sec.ceilingHeight * GZDOOM_SCALE; // Ceiling

            // Find all vertices belonging to this sector by checking linedefs
            Vector<std::pair<float, float>> sectorVerts;

            for (const auto& ld : linedefs)
            {
                if (ld.v1 >= this->vertices.getCount() || ld.v2 >= this->vertices.getCount())
                    continue;
                int rightIdx = ld.right;
                int leftIdx = ld.left;

                // Check if this linedef borders our sector
                bool belongsToSector = false;
                if (rightIdx >= 0 && rightIdx < static_cast<int>(sidedefs.getCount()))
                {
                    if (sidedefs[rightIdx].sector == static_cast<int>(secIdx))
                        belongsToSector = true;
                }
                if (leftIdx >= 0 && leftIdx < static_cast<int>(sidedefs.getCount()))
                {
                    if (sidedefs[leftIdx].sector == static_cast<int>(secIdx))
                        belongsToSector = true;
                }

                if (belongsToSector)
                {
                    float ax = (this->vertices[ld.v1].x - mapCenter2D.x) * GZDOOM_SCALE;
                    float az = -(this->vertices[ld.v1].y - mapCenter2D.y) * GZDOOM_SCALE;
                    float bx = (this->vertices[ld.v2].x - mapCenter2D.x) * GZDOOM_SCALE;
                    float bz = -(this->vertices[ld.v2].y - mapCenter2D.y) * GZDOOM_SCALE;
                    sectorVerts.append({ax, az});
                    sectorVerts.append({bx, bz});
                }
            }

            // Remove duplicates and create simple triangulation for sector
            if (sectorVerts.getCount() >= 3)
            {
                // Simple convex hull/center fan triangulation
                float centerX = 0, centerZ = 0;
                for (const auto& v : sectorVerts)
                {
                    centerX += v.first;
                    centerZ += v.second;
                }
                centerX /= sectorVerts.getCount();
                centerZ /= sectorVerts.getCount();

                // Choose colors based on view mode
                float fr = 0.4f, fg = 0.4f, fb = 0.4f; // Floor color (dark gray)
                float cr = 0.6f, cg = 0.6f, cb = 0.6f; // Ceiling color (light gray)

                if (viewMode == ViewMode::Colors)
                {
                    // Vary colors by sector for identification
                    float hue = (secIdx * 137.5f) / 360.0f; // Golden angle distribution
                    fr = 0.5f + 0.3f * std::sin(hue * Mosaic::MathUtilities::Tau);
                    fg = 0.5f + 0.3f * std::sin((hue + 0.33f) * Mosaic::MathUtilities::Tau);
                    fb = 0.5f + 0.3f * std::sin((hue + 0.66f) * Mosaic::MathUtilities::Tau);
                    cr = fr * 0.8f;
                    cg = fg * 0.8f;
                    cb = fb * 0.8f; // Darker ceiling
                }

                // Add floor triangles (pointing up)
                for (size_t i = 0; i < sectorVerts.getCount(); i++)
                {
                    size_t next = (i + 1) % sectorVerts.getCount();

                    // UV mapping for floor: use world coordinates scaled to texture space
                    float ucenter = centerX * 0.1f, vcenter = centerZ * 0.1f;
                    float u1 = sectorVerts[i].first * 0.1f, v1 = sectorVerts[i].second * 0.1f;
                    float u2 = sectorVerts[next].first * 0.1f, v2 = sectorVerts[next].second * 0.1f;

                    vertices.insert(vertices.end(), {centerX, y0_scaled, centerZ, 0, 1, 0, fr, fg, fb, ucenter, vcenter});
                    vertices.insert(vertices.end(), {sectorVerts[i].first, y0_scaled, sectorVerts[i].second, 0, 1, 0, fr, fg, fb, u1, v1});
                    vertices.insert(vertices.end(), {sectorVerts[next].first, y0_scaled, sectorVerts[next].second, 0, 1, 0, fr, fg, fb, u2, v2});

                    indices.insert(indices.end(), {vertIdx, vertIdx + 1, vertIdx + 2});
                    vertIdx += 3;
                }

                // Add ceiling triangles (pointing down)
                for (size_t i = 0; i < sectorVerts.getCount(); i++)
                {
                    size_t next = (i + 1) % sectorVerts.getCount();

                    // UV mapping for ceiling: use world coordinates scaled to texture space
                    float ucenter = centerX * 0.1f, vcenter = centerZ * 0.1f;
                    float u1 = sectorVerts[next].first * 0.1f, v1 = sectorVerts[next].second * 0.1f;
                    float u2 = sectorVerts[i].first * 0.1f, v2 = sectorVerts[i].second * 0.1f;

                    vertices.insert(vertices.end(), {centerX, y1_scaled, centerZ, 0, -1, 0, cr, cg, cb, ucenter, vcenter});
                    vertices.insert(vertices.end(), {sectorVerts[next].first, y1_scaled, sectorVerts[next].second, 0, -1, 0, cr, cg, cb, u1, v1});
                    vertices.insert(vertices.end(), {sectorVerts[i].first, y1_scaled, sectorVerts[i].second, 0, -1, 0, cr, cg, cb, u2, v2});

                    indices.insert(indices.end(), {vertIdx, vertIdx + 1, vertIdx + 2});
                    vertIdx += 3;
                }
            }
        }

        // Build wall geometry
        for (auto const& ld : linedefs)
        {
            if (ld.v1 >= this->vertices.getCount() || ld.v2 >= this->vertices.getCount())
                continue;
            int const rightIdx = ld.right;
            if (rightIdx < 0 || rightIdx >= static_cast<int>(sidedefs.getCount()))
                continue;
            int const secIdx = sidedefs[static_cast<size_t>(rightIdx)].sector;
            if (secIdx < 0 || secIdx >= static_cast<int>(sectors.getCount()))
                continue;

            Sector const& sec = sectors[static_cast<size_t>(secIdx)];
            float const y0_scaled = sec.floorHeight * GZDOOM_SCALE;
            float const y1_scaled = sec.ceilingHeight * GZDOOM_SCALE;

            // Get wall endpoints and apply GZDoom scaling
            float ax = (static_cast<float>(this->vertices[ld.v1].x) - mapCenter2D.x) * GZDOOM_SCALE;
            float ay = -(static_cast<float>(this->vertices[ld.v1].y) - mapCenter2D.y) * GZDOOM_SCALE; // Flip Y
            float bx = (static_cast<float>(this->vertices[ld.v2].x) - mapCenter2D.x) * GZDOOM_SCALE;
            float by = -(static_cast<float>(this->vertices[ld.v2].y) - mapCenter2D.y) * GZDOOM_SCALE; // Flip Y

            // Calculate wall normal (pointing inward to sector)
            float dx = bx - ax, dz = by - ay;
            float nx = dz, nz = -dx; // Perpendicular
            float len = std::sqrt(nx * nx + nz * nz);
            if (len > 0)
            {
                nx /= len;
                nz /= len;
            }

            // Wall colors based on view mode
            float r = 0.8f, g = 0.7f, b = 0.6f; // Default tan
            if (viewMode == ViewMode::Colors)
            {
                // Vary wall colors for identification
                r = 0.7f + 0.2f * std::sin((ld.v1 + ld.v2) * 0.1f);
                g = 0.6f + 0.2f * std::cos((ld.v1 + ld.v2) * 0.1f);
                b = 0.5f + 0.2f * std::sin((ld.v1 + ld.v2) * 0.15f);
            }
            else if (viewMode == ViewMode::LineOverlay)
            {
                // High contrast for line overlay
                r = g = b = 0.9f;
            }

            // UV mapping for walls: U along wall length, V from floor to ceiling
            float wallLength = std::sqrt(dx * dx + dz * dz);
            float texScale = wallLength * 0.5f; // Scale factor for texture tiling

            // Add quad vertices: bottom-left, bottom-right, top-right, top-left
            vertices.insert(vertices.end(), {ax, y0_scaled, ay, nx, 0.0f, nz, r, g, b, 0.0f, 0.0f});     // 0: bottom-left
            vertices.insert(vertices.end(), {bx, y0_scaled, by, nx, 0.0f, nz, r, g, b, texScale, 0.0f}); // 1: bottom-right
            vertices.insert(vertices.end(), {bx, y1_scaled, by, nx, 0.0f, nz, r, g, b, texScale, 1.0f}); // 2: top-right
            vertices.insert(vertices.end(), {ax, y1_scaled, ay, nx, 0.0f, nz, r, g, b, 0.0f, 1.0f});     // 3: top-left

            // Add quad indices (two triangles)
            indices.insert(indices.end(), {vertIdx + 0, vertIdx + 1, vertIdx + 2});
            indices.insert(indices.end(), {vertIdx + 0, vertIdx + 2, vertIdx + 3});

            vertIdx += 4;
        }

        wallVertexCount = vertices.getCount() / 11; // 11 floats per vertex
        wallIndexCount = indices.getCount();

        if (wallVertexCount == 0)
        {
            geometry3DDirty = false;
            return;
        }

        // Upload to GPU
        glBindVertexArray(vao3D);
        glBindBuffer(GL_ARRAY_BUFFER, vbo3D);
        glBufferData(GL_ARRAY_BUFFER, vertices.getCount() * sizeof(float), vertices, GL_STATIC_DRAW);

        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo3D);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.getCount() * sizeof(uint32), indices, GL_STATIC_DRAW);

        // Setup vertex attributes (matching data layout: pos(3) + normal(3) + color(3) + uv(2))
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 11 * sizeof(float), (void*)0); // aPos at offset 0
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 11 * sizeof(float), (void*)(6 * sizeof(float))); // aCol at offset 6
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, 11 * sizeof(float), (void*)(3 * sizeof(float))); // aNor at offset 3
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, 11 * sizeof(float), (void*)(9 * sizeof(float))); // aUV at offset 9
        glEnableVertexAttribArray(3);

        glBindVertexArray(0);
        geometry3DDirty = false;
    }

    void MapView::setupCamera3D(float viewportWidth, float viewportHeight, float* outMVP) const
    {
        // Perspective projection optimized for GZDoom-scaled world
        float aspect = (viewportHeight > 0.0f) ? (viewportWidth / viewportHeight) : 1.0f;
        float fovY = Mosaic::MathUtilities::DegreesToRadians(cameraFovYDegrees);
        float znear = 0.01f; // Close near plane for scaled coordinates
        float zfar = 100.0f; // Reasonable far plane for scaled world
        float f = 1.0f / std::tan(fovY * 0.5f);

        float P[16] = {
            f / aspect, 0, 0, 0, 0, f, 0, 0, 0, 0, (zfar + znear) / (znear - zfar), -1, 0, 0, (2 * zfar * znear) / (znear - zfar), 0};

        // View matrix - depends on camera mode
        float ex, ey, ez, tx, ty, tz;

        if (cameraMode == CameraMode::Fly)
        {
            // Fly mode: camera at absolute position, look direction from yaw/pitch
            ex = cameraX;
            ey = cameraY;
            ez = cameraZ;

            // Calculate look direction from yaw/pitch
            float cosY = std::cos(cameraYaw), sinY = std::sin(cameraYaw);
            float cosP = std::cos(cameraPitch), sinP = std::sin(cameraPitch);
            tx = ex + cosP * cosY; // Look forward
            ty = ey + sinP;
            tz = ez + cosP * sinY;
        }
        else
        {
            // Turntable mode: orbit around world center
            tx = 0.0f; // Look at world center (geometry is already centered)
            ty = 0.0f;
            tz = 0.0f;

            float cyaw = cameraYaw;
            float cpitch = std::clamp(cameraPitch, -1.4f, 1.4f);
            float cosY = std::cos(cyaw), sinY = std::sin(cyaw);
            float cosP = std::cos(cpitch), sinP = std::sin(cpitch);
            ex = tx + cameraDistance * cosP * cosY;
            ey = ty + cameraDistance * sinP;
            ez = tz + cameraDistance * cosP * sinY;
        }

        // Build view matrix
        float fx = tx - ex, fy = ty - ey, fz = tz - ez;
        float fl = std::sqrt(fx * fx + fy * fy + fz * fz);
        if (fl > 0)
        {
            fx /= fl;
            fy /= fl;
            fz /= fl;
        }

        float ux = 0, uy = 1, uz = 0; // Up vector
        float sx = fy * uz - fz * uy;
        float sy = fz * ux - fx * uz;
        float sz = fx * uy - fy * ux;
        float sl = std::sqrt(sx * sx + sy * sy + sz * sz);
        if (sl > 0)
        {
            sx /= sl;
            sy /= sl;
            sz /= sl;
        }

        float ux2 = sy * fz - sz * fy;
        float uy2 = sz * fx - sx * fz;
        float uz2 = sx * fy - sy * fx;

        float V[16] = {
            sx, ux2, -fx, 0, sy, uy2, -fy, 0, sz, uz2, -fz, 0, -(sx * ex + sy * ey + sz * ez), -(ux2 * ex + uy2 * ey + uz2 * ez), fx * ex + fy * ey + fz * ez, 1};

        // Multiply P * V -> MVP
        for (int i = 0; i < 4; ++i)
        {
            for (int j = 0; j < 4; ++j)
            {
                outMVP[i * 4 + j] = 0;
                for (int k = 0; k < 4; ++k)
                {
                    outMVP[i * 4 + j] += P[i * 4 + k] * V[k * 4 + j];
                }
            }
        }
    }

    bool MapView::ensurePalette(ArchiveProvider* archiveProvider)
    {
        if (paletteLoaded)
            return true;
        if (archiveProvider == nullptr)
            return false;
        Vector<uint8> pal = archiveProvider->readEntryData("PLAYPAL!0");
        if (pal.isEmpty())
            pal = archiveProvider->readEntryData("PLAYPAL");
        if (pal.getCount() < 256u * 3u)
            return false;
        for (size_t i = 0; i < 256u; ++i)
        {
            palette[i * 3 + 0] = pal[i * 3 + 0];
            palette[i * 3 + 1] = pal[i * 3 + 1];
            palette[i * 3 + 2] = pal[i * 3 + 2];
        }
        paletteLoaded = true;
        return true;
    }

    static String toUpperCopy(String s)
    {
        return StringUtilities::toUpper(s);
    }

    GLuint MapView::getFlatTexture(String const& name, ArchiveProvider* archiveProvider)
    {
        if (name.isEmpty())
            return 0;
        String key = toUpperCopy(name);
        if (key == "-" || key == "F_SKY1")
            return 0;
        auto it = flatNameToTexture.findFirstOf(key);
        if (it != flatNameToTexture.end())
            return it->second;
        if (!ensurePalette(archiveProvider))
            return 0;
        Vector<uint8> data = archiveProvider->readEntryData(key);
        if (data.getCount() != 64u * 64u)
            return 0;
        Vector<uint8> rgba(64u * 64u * 4u);
        for (size_t i = 0; i < 64u * 64u; ++i)
        {
            uint8 idx = data[i];
            rgba[i * 4 + 0] = palette[idx * 3 + 0];
            rgba[i * 4 + 1] = palette[idx * 3 + 1];
            rgba[i * 4 + 2] = palette[idx * 3 + 2];
            rgba[i * 4 + 3] = 255u;
        }
        GLuint tex = 0;
        glGenTextures(1, &tex);
        glBindTexture(GL_TEXTURE_2D, tex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 64, 64, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
        glBindTexture(GL_TEXTURE_2D, 0);
        flatNameToTexture[key] = tex;
        return tex;
    }

    // Doom wall textures are composed from patches; to get reliable thumbs, read TEXTURE1/2 and PNAMES, then compose.
    // As a simple fallback when definitions are missing, try a raw 128x128 8bpp lump.
    GLuint MapView::getWallTexture(String const& name, ArchiveProvider* archiveProvider)
    {
        if (name.isEmpty())
            return 0;
        String key = toUpperCopy(name);
        if (key == "-")
            return 0;
        auto it = wallNameToTexture.findFirstOf(key);
        if (it != wallNameToTexture.end())
            return it->second;
        if (!ensurePalette(archiveProvider))
            return 0;
        // Try TEXTURE1 then TEXTURE2
        auto composeTexture = [&](Vector<uint8> const& lump) -> GLuint
        {
            if (lump.getCount() < 4)
                return 0;
            uint32 numTextures = rd32(lump, 0);
            if (lump.getCount() < 4 + numTextures * 4)
                return 0;

            for (uint32 i = 0; i < numTextures; ++i)
            {
                uint32 ofs = rd32(lump, 4 + i * 4);
                if (ofs + 22 > lump.getCount())
                    continue;
                // Name is 8 bytes
                String tname(reinterpret_cast<char const*>(&lump[ofs]), 8);
                size_t z = tname.findFirstOf('\0');
                if (z != String::InvalidIndex)
                    tname.resize(z);
                size_t p = tname.find_last_not_of(' ');
                if (p != String::InvalidIndex)
                    tname.resize(p + 1);
                String upperName = toUpperCopy(tname);
                if (upperName != key)
                    continue;
                int16_t width = static_cast<int16_t>(rd16(lump, ofs + 12));
                int16_t height = static_cast<int16_t>(rd16(lump, ofs + 14));
                uint16_t patchCount = rd16(lump, ofs + 20);
                if (width <= 0 || height <= 0 || width > 512 || height > 512)
                    return 0;
                Vector<uint8> rgba(static_cast<size_t>(width) * height * 4, 0);
                // PNAMES required for patch name to lump mapping
                Vector<uint8> pnames = archiveProvider->readEntryData("PNAMES");
                Vector<String> patchNames;
                if (pnames.getCount() >= 4)
                {
                    uint32 n = rd32(pnames, 0);

                    if (pnames.getCount() >= 4 + n * 8)
                    {
                        patchNames.reserve(n);
                        for (uint32 pi = 0; pi < n; ++pi)
                        {
                            String pname(reinterpret_cast<char const*>(&pnames[4 + pi * 8]), 8);
                            size_t z2 = pname.findFirstOf('\0');

                            if (z2 != String::InvalidIndex)
                                pname.resize(z2);
                            size_t p2 = pname.find_last_not_of(' ');

                            if (p2 != String::InvalidIndex)
                                pname.resize(p2 + 1);
                            patchNames.append(toUpperCopy(pname));
                        }
                    }
                }
                // Iterate patches
                size_t patchBase = ofs + 22;
                for (uint16_t pi = 0; pi < patchCount; ++pi)
                {
                    size_t po = patchBase + pi * 10;

                    if (po + 10 > lump.getCount())
                        break;
                    int16_t originX = static_cast<int16_t>(rd16(lump, po + 0));
                    int16_t originY = static_cast<int16_t>(rd16(lump, po + 2));
                    uint16_t pindex = rd16(lump, po + 4);
                    // Get patch lump
                    if (pindex >= patchNames.getCount())
                        continue;
                    Vector<uint8> patch = archiveProvider->readEntryData(patchNames[pindex]);

                    if (patch.getCount() < 8)
                        continue;
                    int16_t pw = static_cast<int16_t>(rd16(patch, 0));
                    int16_t ph = static_cast<int16_t>(rd16(patch, 2));

                    if (pw <= 0 || ph <= 0)
                        continue;
                    // Column offsets table at +8 (pw uint32 entries)
                    if (patch.getCount() < static_cast<size_t>(8 + pw * 4))
                        continue;
                    // Blit posts
                    for (int x = 0; x < pw; ++x)
                    {
                        uint32 colOfs = rd32(patch, 8 + x * 4);
                        if (colOfs >= patch.getCount())
                            continue;
                        size_t cursor = colOfs;
                        while (cursor < patch.getCount())
                        {
                            uint8 rowStart = patch[cursor++];

                            if (rowStart == 255)
                                break; // end of column
                            if (cursor + 1 >= patch.getCount())
                                break;
                            uint8 postLen = patch[cursor++];
                            cursor++; // skip padding
                            for (uint8 yi = 0; yi < postLen && cursor < patch.getCount(); ++yi)
                            {
                                int dstX = originX + x;
                                int dstY = originY + rowStart + yi;
                                if (dstX >= 0 && dstX < width && dstY >= 0 && dstY < height)
                                {
                                    uint8 idx = patch[cursor];
                                    size_t di = (static_cast<size_t>(dstY) * width + dstX) * 4;
                                    rgba[di + 0] = palette[idx * 3 + 0];
                                    rgba[di + 1] = palette[idx * 3 + 1];
                                    rgba[di + 2] = palette[idx * 3 + 2];
                                    rgba[di + 3] = 255u;
                                }
                                ++cursor;
                            }
                            cursor++; // skip trailing padding
                        }
                    }
                }
                GLuint tex = 0;
                glGenTextures(1, &tex);
                glBindTexture(GL_TEXTURE_2D, tex);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
                glBindTexture(GL_TEXTURE_2D, 0);
                return tex;
            }

            return 0;
        };
        Vector<uint8> t1 = archiveProvider->readEntryData("TEXTURE1");
        GLuint composed = 0;
        if (!t1.isEmpty())
            composed = composeTexture(t1);
        if (!composed)
        {
            Vector<uint8> t2 = archiveProvider->readEntryData("TEXTURE2");
            if (!t2.isEmpty())
                composed = composeTexture(t2);
        }

        if (!composed)
        {
            // Fallback: raw 128x128 lump
            Vector<uint8> data = archiveProvider->readEntryData(key);
            if (data.getCount() == 128u * 128u)
            {
                Vector<uint8> rgba(128u * 128u * 4u);
                for (size_t i = 0; i < 128u * 128u; ++i)
                {
                    uint8 idx = data[i];
                    rgba[i * 4 + 0] = palette[idx * 3 + 0];
                    rgba[i * 4 + 1] = palette[idx * 3 + 1];
                    rgba[i * 4 + 2] = palette[idx * 3 + 2];
                    rgba[i * 4 + 3] = 255u;
                }
                glGenTextures(1, &composed);
                glBindTexture(GL_TEXTURE_2D, composed);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 128, 128, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
                glBindTexture(GL_TEXTURE_2D, 0);
            }
        }

        if (composed)
        {
            wallNameToTexture[key] = composed;
        }
        return composed;
    }

    static inline float floorModFloat(float x, float m)
    {
        float r = std::fmod(x, m);
        if (r < 0)
            r += m;
        return r;
    }

    void MapView::renderSectorFlatsToFBO(int width, int height)
    {
        if (fillMode == FillMode::None || sectors.isEmpty() || linedefs.isEmpty() || vertices.isEmpty())
            return;

        // Open archive for flat reads
        String archive, entry;
        if (!splitArchivePath(documentPath, archive, entry))
            return;
        Provider* base = extensionService ? extensionService->getProviderForFile(archive, "archive") : nullptr;
        auto* archiveProvider = dynamic_cast<ArchiveProvider*>(base);
        if (!archiveProvider || !archiveProvider->openArchive(archive))
            return;
        ensurePalette(archiveProvider);

        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glViewport(0, 0, width, height);
        glDisable(GL_DEPTH_TEST);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        // Compute bounds center for transform
        int minx = vertices[0].x, maxx = vertices[0].x, miny = vertices[0].y, maxy = vertices[0].y;
        for (auto const& v : vertices)
        {
            minx = std::min<int>(minx, v.x);
            maxx = std::max<int>(maxx, v.x);
            miny = std::min<int>(miny, v.y);
            maxy = std::max<int>(maxy, v.y);
        }
        float cx = (minx + maxx) * 0.5f;
        float cy = (miny + maxy) * 0.5f;

        glUseProgram(shaderProgramTex);
        GLint locCenter = glGetUniformLocation(shaderProgramTex, "uCenter");
        GLint locPan = glGetUniformLocation(shaderProgramTex, "uPan");
        GLint locViewport = glGetUniformLocation(shaderProgramTex, "uViewport");
        GLint locZoom = glGetUniformLocation(shaderProgramTex, "uZoom");
        GLint locTex = glGetUniformLocation(shaderProgramTex, "uTex");
        glUniform2f(locCenter, cx, cy);
        glUniform2f(locPan, pan.x, pan.y);
        glUniform2f(locViewport, static_cast<float>(width), static_cast<float>(height));
        glUniform1f(locZoom, zoom);
        glUniform1i(locTex, 0);

        // Build oriented edges per sector and triangulate simple loops
        auto drawSector = [&](int si)
        {
            if (si < 0 || si >= static_cast<int>(sectors.getCount()))
                return;
            String const& texName = (fillMode == FillMode::Floor) ? sectors[static_cast<size_t>(si)].floorTex : sectors[static_cast<size_t>(si)].ceilTex;
            GLuint tex = getFlatTexture(texName, archiveProvider);
            if (tex == 0)
                return;

            struct Edge
            {
                uint16_t a;
                uint16_t b;
            };
            Vector<Edge> edges;
            edges.reserve(64);

            for (auto const& ld : linedefs)
            {
                if (ld.right >= 0 && ld.right < static_cast<int>(sidedefs.getCount()) && sidedefs[static_cast<size_t>(ld.right)].sector == si)
                {
                    edges.append({ld.v2, ld.v1}); // interior on left
                }
                if (ld.left >= 0 && ld.left < static_cast<int>(sidedefs.getCount()) && sidedefs[static_cast<size_t>(ld.left)].sector == si)
                {
                    edges.append({ld.v1, ld.v2}); // interior on left
                }
            }

            if (edges.getCount() < 3)
                return;
            // Build loops
            Vector<Vector<uint16_t>> loops;
            while (!edges.isEmpty())
            {
                Vector<uint16_t> loop;
                Edge e = edges.back();
                edges.pop_back();
                loop.append(e.a);
                loop.append(e.b);
                uint16_t curr = e.b;
                bool closed = false;
                for (size_t guard = 0; guard < 4096 && !edges.isEmpty(); ++guard)
                {
                    bool advanced = false;

                    for (size_t i = 0; i < edges.getCount(); ++i)
                    {
                        if (edges[i].a == curr)
                        {
                            uint16_t nxt = edges[i].b;
                            loop.append(nxt);
                            curr = nxt;
                            edges.remove(edges.begin() + static_cast<long>(i));
                            advanced = true;

                            if (curr == loop.front())
                            {
                                closed = true;
                            }
                            break;
                        }
                    }

                    if (closed || !advanced)
                        break;
                }
                if (loop.getCount() >= 4 && loop.front() == loop.back())
                {
                    loop.pop_back();
                }
                if (loop.getCount() >= 3)
                    loops.append(std::move(loop));
            }

            if (loops.isEmpty())
                return;

            auto polygonArea = [&](Vector<uint16_t> const& idxs) -> float
            {
                double a = 0.0;
                for (size_t i = 0, n = idxs.getCount(); i < n; ++i)
                {
                    ImVec2 p0(vertices[idxs[i]].x, vertices[idxs[i]].y);
                    ImVec2 p1(vertices[idxs[(i + 1) % n]].x, vertices[idxs[(i + 1) % n]].y);
                    a += static_cast<double>(p0.x) * p1.y - static_cast<double>(p1.x) * p0.y;
                }
                return static_cast<float>(a * 0.5);
            };

            auto pointInTri = [&](ImVec2 p, ImVec2 a, ImVec2 b, ImVec2 c) -> bool
            {
                auto s = [](ImVec2 p1, ImVec2 p2, ImVec2 p3)
                {
                    return (p1.x - p3.x) * (p2.y - p3.y) - (p2.x - p3.x) * (p1.y - p3.y);
                };
                bool b1 = s(p, a, b) < 0.0f;
                bool b2 = s(p, b, c) < 0.0f;
                bool b3 = s(p, c, a) < 0.0f;
                return (b1 == b2) && (b2 == b3);
            };

            auto triangulate = [&](Vector<uint16_t> idxs, Vector<float>& outVerts)
            {
                // Ensure CCW
                if (polygonArea(idxs) < 0.0f)
                    std::reverse(idxs.begin(), idxs.end());
                Vector<uint16_t> vtx = idxs;
                auto isConvex = [&](size_t i0, size_t i1, size_t i2) -> bool
                {
                    ImVec2 a(vertices[vtx[i0]].x, vertices[vtx[i0]].y);
                    ImVec2 b(vertices[vtx[i1]].x, vertices[vtx[i1]].y);
                    ImVec2 c(vertices[vtx[i2]].x, vertices[vtx[i2]].y);
                    float cross = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
                    return cross > 0.0f;
                };
                auto uvFor = [&](ImVec2 p) -> ImVec2
                {
                    // Doom flats tile in world space, origin at sector space; flip Y to match our VS flip
                    float u = floorModFloat(p.x, 64.0f) / 64.0f;
                    float v = floorModFloat(-p.y, 64.0f) / 64.0f;
                    return ImVec2(u, v);
                };
                size_t guard = 0;
                while (vtx.getCount() >= 3 && guard++ < 8192)
                {
                    bool clipped = false;

                    for (size_t i = 0; i < vtx.getCount(); ++i)
                    {
                        size_t i0 = (i + vtx.getCount() - 1) % vtx.getCount();
                        size_t i1 = i;
                        size_t i2 = (i + 1) % vtx.getCount();
                        if (!isConvex(i0, i1, i2))
                            continue;
                        ImVec2 a(vertices[vtx[i0]].x, vertices[vtx[i0]].y);
                        ImVec2 b(vertices[vtx[i1]].x, vertices[vtx[i1]].y);
                        ImVec2 c(vertices[vtx[i2]].x, vertices[vtx[i2]].y);
                        bool anyInside = false;
                        for (size_t j = 0; j < vtx.getCount(); ++j)
                        {
                            if (j == i0 || j == i1 || j == i2)
                                continue;
                            ImVec2 p(vertices[vtx[j]].x, vertices[vtx[j]].y);

                            if (pointInTri(p, a, b, c))
                            {
                                anyInside = true;
                                break;
                            }
                        }

                        if (anyInside)
                            continue;
                        // Emit triangle a,b,c with UVs
                        ImVec2 uva = uvFor(a), uvb = uvFor(b), uvc = uvFor(c);
                        outVerts.insert(outVerts.end(), {a.x, a.y, uva.x, uva.y, b.x, b.y, uvb.x, uvb.y, c.x, c.y, uvc.x, uvc.y});
                        vtx.remove(vtx.begin() + static_cast<long>(i1));
                        clipped = true;
                        break;
                    }

                    if (!clipped)
                        break; // failed
                }
            };

            Vector<float> tri;

            for (auto const& loop : loops)
            {
                triangulate(loop, tri);
            }

            if (tri.isEmpty())
                return;
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, tex);
            GLuint vao2 = 0, vbo2 = 0;
            glGenVertexArrays(1, &vao2);
            glGenBuffers(1, &vbo2);
            glBindVertexArray(vao2);
            glBindBuffer(GL_ARRAY_BUFFER, vbo2);
            glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(tri.getCount() * sizeof(float)), tri, GL_STREAM_DRAW);
            glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
            glEnableVertexAttribArray(0);
            glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));
            glEnableVertexAttribArray(1);
            glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(tri.getCount() / 4));
            glBindVertexArray(0);
            glDeleteVertexArrays(1, &vao2);
            glDeleteBuffers(1, &vbo2);
        };

        // Draw all sectors
        for (int si = 0; si < static_cast<int>(sectors.getCount()); ++si)
        {
            drawSector(si);
        }

        glDisable(GL_BLEND);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    void MapView::ensureBuffers()
    {
        if (vao)
            return;
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        // removed ebo generation
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, 0, nullptr, GL_DYNAMIC_DRAW);
        glVertexAttribPointer(0, 2, GL_SHORT, GL_FALSE, sizeof(Vertex), (void*)0);
        glEnableVertexAttribArray(0);
        glBindVertexArray(0);
    }

    void MapView::updateBuffers()
    {
        if (!vao)
            ensureBuffers();
        // Upload vertices as short pairs
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        if (!vertices.isEmpty())
            glBufferData(GL_ARRAY_BUFFER, vertices.getCount() * sizeof(Vertex), vertices, GL_STATIC_DRAW);
        glBindBuffer(GL_ARRAY_BUFFER, 0);

        // No index buffer path in current pipeline
    }

    void MapView::ensureRenderTarget(int width, int height)
    {
        if (width <= 0 || height <= 0)
            return;
        if (!colorTex)
        {
            glGenTextures(1, &colorTex);
            glBindTexture(GL_TEXTURE_2D, colorTex);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glBindTexture(GL_TEXTURE_2D, 0);
        }

        if (!fbo)
            glGenFramebuffers(1, &fbo);
        if (fbWidth != width || fbHeight != height)
        {
            fbWidth = width;
            fbHeight = height;
            glBindTexture(GL_TEXTURE_2D, colorTex);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, fbWidth, fbHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
            glBindTexture(GL_TEXTURE_2D, 0);
            glBindFramebuffer(GL_FRAMEBUFFER, fbo);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, colorTex, 0);
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
        }
    }

    void MapView::ensureRenderTarget3D(int width, int height)
    {
        if (width <= 0 || height <= 0)
            return;
        if (!colorTex3D)
        {
            glGenTextures(1, &colorTex3D);
            glBindTexture(GL_TEXTURE_2D, colorTex3D);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glBindTexture(GL_TEXTURE_2D, 0);
        }

        if (!depthRbo3D)
            glGenRenderbuffers(1, &depthRbo3D);
        if (!fbo3D)
            glGenFramebuffers(1, &fbo3D);
        if (fb3DWidth != width || fb3DHeight != height)
        {
            fb3DWidth = width;
            fb3DHeight = height;
            glBindTexture(GL_TEXTURE_2D, colorTex3D);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, fb3DWidth, fb3DHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
            glBindTexture(GL_TEXTURE_2D, 0);
            glBindRenderbuffer(GL_RENDERBUFFER, depthRbo3D);
            glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, fb3DWidth, fb3DHeight);
            glBindRenderbuffer(GL_RENDERBUFFER, 0);
            glBindFramebuffer(GL_FRAMEBUFFER, fbo3D);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, colorTex3D, 0);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, depthRbo3D);
            GLenum drawBuf = GL_COLOR_ATTACHMENT0;
            glDrawBuffers(1, &drawBuf);
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
        }
    }

    void MapView::render3DView()
    {
        if (!ImGui::beginChild("MapCanvas3D", ImVec2(0, 0), ImGui::ChildFlags::None, ImGui::WindowFlags::NoScrollWithMouse))
        {
            ImGui::endChild();
            return;
        }

        // Get archive provider for texture loading
        String archive, entry;
        ArchiveProvider* archiveProvider = nullptr;
        if (splitArchivePath(documentPath, archive, entry))
        {
            Provider* base = extensionService ? extensionService->getProviderForFile(archive, "archive") : nullptr;
            archiveProvider = dynamic_cast<ArchiveProvider*>(base);
            if (archiveProvider && !archiveProvider->openArchive(archive))
            {
                archiveProvider = nullptr; // Failed to open
            }
        }

        ImVec2 const origin = ImGui::GetCursorScreenPos();
        (void)origin;
        ImVec2 const size = ImGui::getContentSize();

        ensureGL();
        ensureRenderTarget3D(static_cast<int>(size.x), static_cast<int>(size.y));

        // Auto-fit camera once or when requested
        if (!autoFit3DApplied && !vertices.isEmpty())
        {
            int minx = vertices[0].x, maxx = vertices[0].x, miny = vertices[0].y, maxy = vertices[0].y;

            for (auto const& v : vertices)
            {
                minx = std::min(minx, static_cast<int>(v.x));
                maxx = std::max(maxx, static_cast<int>(v.x));
                miny = std::min(miny, static_cast<int>(v.y));
                maxy = std::max(maxy, static_cast<int>(v.y));
            }
            float const cx = (minx + maxx) * 0.5f;
            float const cy = (miny + maxy) * 0.5f;
            mapCenter2D = ImVec2(cx, cy);
            int16_t minFloor = 0, maxCeil = 128;
            if (!sectors.isEmpty())
            {
                minFloor = sectors[0].floorHeight;
                maxCeil = sectors[0].ceilingHeight;
                for (auto const& s : sectors)
                {
                    minFloor = std::min<int16_t>(minFloor, s.floorHeight);
                    maxCeil = std::max<int16_t>(maxCeil, s.ceilingHeight);
                }
            }
            float const w = static_cast<float>(maxx - minx);
            float const h = static_cast<float>(maxy - miny);
            (void)maxCeil;
            (void)minFloor; // Suppress unused warnings

            // Use GZDoom-compatible distance scaling
            const float GZDOOM_SCALE = 1.0f / 65536.0f;
            float mapWidth = w * GZDOOM_SCALE;
            float mapHeight = h * GZDOOM_SCALE;
            cameraDistance = std::max(mapWidth, mapHeight) * 2.0f; // Reasonable distance for scaled coordinates
            cameraYaw = 0.0f;                                      // Look straight ahead
            cameraPitch = -0.3f;                                   // Look down slightly
            autoFit3DApplied = true;
        }

        // Use the new efficient camera setup
        float MVP[16];
        setupCamera3D(size.x, size.y, MVP);

        // Render into 3D framebuffer
        glBindFramebuffer(GL_FRAMEBUFFER, fbo3D);
        glViewport(0, 0, static_cast<GLsizei>(size.x), static_cast<GLsizei>(size.y));
        glEnable(GL_DEPTH_TEST);
        glClearColor(0.1f, 0.1f, 0.1f, 1.0f); // Dark gray background
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // Draw a simple ground grid around the center
        if (showGrid3D && shaderProgram3D)
        {
            glUseProgram(shaderProgram3D);
            GLint locMvp = glGetUniformLocation(shaderProgram3D, "uMVP");
            GLint locUseVtxCol = glGetUniformLocation(shaderProgram3D, "uUseVtxCol");
            GLint locSolidCol = glGetUniformLocation(shaderProgram3D, "uSolidCol");
            GLint locLit = glGetUniformLocation(shaderProgram3D, "uLit");
            glUniformMatrix4fv(locMvp, 1, GL_FALSE, MVP);
            glUniform1i(locUseVtxCol, 0); // Use solid color for grid
            glUniform4f(locSolidCol, 0.2f, 0.22f, 0.28f, 1.0f);
            glUniform1i(locLit, 0); // No lighting for grid
            Vector<float> grid;
            int const half = 16;
            float const step = 128.0f;
            float const tx = mapCenter2D.x;
            float const tz = -mapCenter2D.y; // Doom Y -> -Z
            for (int i = -half; i <= half; ++i)
            {
                float x = tx + i * step;
                grid.append(x);
                grid.append(0.0f);
                grid.append(tz - half * step);
                grid.append(x);
                grid.append(0.0f);
                grid.append(tz + half * step);
                float z = tz + i * step;
                grid.append(tx - half * step);
                grid.append(0.0f);
                grid.append(z);
                grid.append(tx + half * step);
                grid.append(0.0f);
                grid.append(z);
            }
            GLuint vaoG = 0, vboG = 0;
            glGenVertexArrays(1, &vaoG);
            glGenBuffers(1, &vboG);
            glBindVertexArray(vaoG);
            glBindBuffer(GL_ARRAY_BUFFER, vboG);
            glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(grid.getCount() * sizeof(float)), grid, GL_STREAM_DRAW);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
            glEnableVertexAttribArray(0);
            glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(grid.getCount() / 3));
            glBindVertexArray(0);
            glDeleteVertexArrays(1, &vaoG);
            glDeleteBuffers(1, &vboG);
        }

        // Simple working 3D view with wireframe walls
        glEnable(GL_DEPTH_TEST);

        // Clear to a distinctive color to show the 3D view is working
        glClearColor(0.1f, 0.1f, 0.2f, 1.0f); // Dark blue background
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // Render proper 3D geometry using the efficient system
        if (geometry3DDirty)
        {
            update3DGeometry();
        }

        if (shaderProgram3D && wallIndexCount > 0)
        {
            glUseProgram(shaderProgram3D);

            // Setup camera and render 3D walls
            float MVP[16];
            setupCamera3D(size.x, size.y, MVP);

            glUniformMatrix4fv(glGetUniformLocation(shaderProgram3D, "uMVP"), 1, GL_FALSE, MVP);
            glUniform1i(glGetUniformLocation(shaderProgram3D, "uUseVtxCol"), viewMode != ViewMode::Texture ? 1 : 0);
            glUniform1i(glGetUniformLocation(shaderProgram3D, "uLit"), enableLighting ? 1 : 0);
            glUniform1i(glGetUniformLocation(shaderProgram3D, "uUseTex"), viewMode == ViewMode::Texture ? 1 : 0);
            glUniform1i(glGetUniformLocation(shaderProgram3D, "uPaletteMode"), 0); // Use direct RGB for now

            // Set light direction for consistent lighting
            glUniform3f(glGetUniformLocation(shaderProgram3D, "uLightDir"), 0.5f, -0.7f, 0.3f);

            // Bind a default texture for texture mode (we'll improve this later with actual texture loading per surface)
            if (viewMode == ViewMode::Texture)
            {
                // Try to get a wall texture for demonstration
                GLuint demoTexture = getWallTexture("STARTAN3", archiveProvider);
                if (!demoTexture)
                {
                    demoTexture = getWallTexture("BROWNGRN", archiveProvider);
                }
                if (!demoTexture)
                {
                    demoTexture = getFlatTexture("FLOOR4_8", archiveProvider);
                }

                if (demoTexture)
                {
                    glActiveTexture(GL_TEXTURE0);
                    glBindTexture(GL_TEXTURE_2D, demoTexture);
                    glUniform1i(glGetUniformLocation(shaderProgram3D, "uTexture"), 0);
                }
            }

            // Configure rendering based on view mode and options
            if (showWireframe)
            {
                glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
                glLineWidth(1.0f);
            }
            else
            {
                glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
            }

            // Enable/disable depth testing and blending based on view mode
            glEnable(GL_DEPTH_TEST);
            if (viewMode == ViewMode::LineOverlay)
            {
                glEnable(GL_BLEND);
                glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
                // Apply line overlay transparency
                glUniform4f(glGetUniformLocation(shaderProgram3D, "uSolidCol"), 1.0f, 1.0f, 1.0f, lineOverlayAlpha);
            }
            else
            {
                glDisable(GL_BLEND);
            }

            // Render main geometry
            glBindVertexArray(vao3D);
            glDrawElements(GL_TRIANGLES, wallIndexCount, GL_UNSIGNED_INT, 0);

            // Reset polygon mode for UI rendering
            glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        }

        // Render grid if enabled
        if (showGrid3D)
        {
            renderGrid3D(size.x, size.y);
        }

        glBindFramebuffer(GL_FRAMEBUFFER, 0);

        // Present the 3D texture
        ImGui::Image(reinterpret_cast<void*>(static_cast<intptr_t>(colorTex3D)), size);

        // Professional 3D input handling with Mac trackpad support
        ImGuiIO& io = ImGui::GetIO();
        if (ImGui::isWindowHovered())
        {
            // Handle camera mode-specific input
            if (cameraMode == CameraMode::Turntable)
            {
                // Turntable mode: right-drag to orbit, wheel to zoom
                if (ImGui::isMouseDragging(ImGui::MouseButton::Right))
                {
                    ImVec2 d = io.MouseDelta;
                    cameraYaw -= d.x * 0.005f;
                    cameraPitch -= d.y * 0.005f;
                    cameraPitch = std::clamp(cameraPitch, -1.4f, 1.4f);
                }

                // Mouse wheel zoom
                if (io.MouseWheel != 0.0f)
                {
                    float const zoomFactor = (io.MouseWheel > 0.0f) ? 0.9f : 1.1f;
                    cameraDistance = std::clamp(cameraDistance * zoomFactor, 0.1f, 100.0f);
                }

                // Mac trackpad: Option+drag for rotation, pinch for zoom
                if (io.KeyAlt && ImGui::isMouseDragging(ImGui::MouseButton::Left))
                {
                    ImVec2 d = io.MouseDelta;
                    cameraYaw -= d.x * 0.005f;
                    cameraPitch -= d.y * 0.005f;
                    cameraPitch = std::clamp(cameraPitch, -1.4f, 1.4f);
                }
            }
            else if (cameraMode == CameraMode::Fly)
            {
                // Fly mode: right-drag for mouse look
                if (ImGui::isMouseDragging(ImGui::MouseButton::Right))
                {
                    ImVec2 d = io.MouseDelta;
                    cameraYaw -= d.x * 0.005f;
                    cameraPitch -= d.y * 0.005f;
                    cameraPitch = std::clamp(cameraPitch, -1.5f, 1.5f);
                }

                // WASD movement (scaled for world coordinates)
                const float MOVE_SPEED = 0.1f;
                float cosY = std::cos(cameraYaw), sinY = std::sin(cameraYaw);

                if (ImGui::IsKeyDown(ImGuiKey_W))
                {
                    cameraX += MOVE_SPEED * cosY;
                    cameraZ += MOVE_SPEED * sinY;
                }
                if (ImGui::IsKeyDown(ImGuiKey_S))
                {
                    cameraX -= MOVE_SPEED * cosY;
                    cameraZ -= MOVE_SPEED * sinY;
                }
                if (ImGui::IsKeyDown(ImGuiKey_A))
                {
                    cameraX -= MOVE_SPEED * sinY;
                    cameraZ += MOVE_SPEED * cosY;
                }
                if (ImGui::IsKeyDown(ImGuiKey_D))
                {
                    cameraX += MOVE_SPEED * sinY;
                    cameraZ -= MOVE_SPEED * cosY;
                }
                if (ImGui::IsKeyDown(ImGuiKey_Space))
                {
                    cameraY += MOVE_SPEED;
                }
                if (ImGui::IsKeyDown(ImGuiKey_LeftShift))
                {
                    cameraY -= MOVE_SPEED;
                }

                // Mouse wheel for forward/back movement in fly mode
                if (io.MouseWheel != 0.0f)
                {
                    float move = io.MouseWheel * MOVE_SPEED * 2.0f;
                    cameraX += move * cosY;
                    cameraZ += move * sinY;
                }
            }

            // Universal controls
            // Middle mouse drag for panning in both modes
            if (ImGui::isMouseDragging(ImGui::MouseButton::Middle))
            {
                ImVec2 d = io.MouseDelta;
                if (cameraMode == CameraMode::Fly)
                {
                    // Strafe in fly mode
                    const float PAN_SPEED = 0.001f;
                    float cosY = std::cos(cameraYaw), sinY = std::sin(cameraYaw);
                    cameraX -= d.x * PAN_SPEED * sinY;
                    cameraZ += d.x * PAN_SPEED * cosY;
                    cameraY += d.y * PAN_SPEED;
                }
                else
                {
                    // This could adjust turntable center if needed
                }
            }
        }

        ImGui::endChild();
    }

    bool MapView::loadPatchNames(ArchiveProvider* archiveProvider)
    {
        if (!patchNames.isEmpty())
            return true; // Already loaded

        Vector<unsigned char> pnamesData = archiveProvider->readEntryData("PNAMES");
        if (pnamesData.getCount() < 4)
        {
            printf("Warning: Could not load PNAMES lump\n");
            return false;
        }

        // PNAMES format: uint32 count, then count * 8-byte null-terminated strings
        uint32 count = *reinterpret_cast<const uint32*>(pnamesData);
        if (pnamesData.getCount() < 4 + count * 8)
            return false;

        patchNames.reserve(count);
        const char* namePtr = reinterpret_cast<const char*>(pnamesData + 4);

        for (uint32 i = 0; i < count; i++)
        {
            String name(namePtr, strnlen(namePtr, 8)); // Max 8 chars, null-terminated
            patchNames.append(name);
            namePtr += 8;
        }

        printf("Loaded %zu patch names\n", patchNames.getCount());
        return true;
    }

    bool MapView::loadTextureDefinitions(ArchiveProvider* archiveProvider)
    {
        if (!doomTextures.isEmpty())
            return true; // Already loaded

        // Load TEXTURE1 (required)
        Vector<unsigned char> texture1Data = archiveProvider->readEntryData("TEXTURE1");
        if (texture1Data.getCount() < 4)
        {
            printf("Warning: Could not load TEXTURE1 lump\n");
            return false;
        }

        // TEXTURE1 format: uint32 count, uint32[count] offsets, then texture definitions
        uint32 count1 = *reinterpret_cast<const uint32*>(texture1Data);
        if (texture1Data.getCount() < 4 + count1 * 4)
            return false;

        const uint32* offsets1 = reinterpret_cast<const uint32*>(texture1Data + 4);

        // Parse TEXTURE1 definitions
        for (uint32 i = 0; i < count1; i++)
        {
            if (offsets1[i] + 22 > texture1Data.getCount())
                continue; // Basic header size

            const unsigned char* texPtr = texture1Data + offsets1[i];
            DoomTexture tex;
            tex.name = String(reinterpret_cast<const char*>(texPtr), strnlen(reinterpret_cast<const char*>(texPtr), 8));
            tex.width = *reinterpret_cast<const uint16_t*>(texPtr + 12);
            tex.height = *reinterpret_cast<const uint16_t*>(texPtr + 14);
            uint16_t patchCount = *reinterpret_cast<const uint16_t*>(texPtr + 20);

            // Load patch definitions
            const unsigned char* patchPtr = texPtr + 22;

            for (uint16_t p = 0; p < patchCount && patchPtr + 10 <= texture1Data + texture1Data.getCount(); p++)
            {
                DoomPatch patch;
                patch.originX = *reinterpret_cast<const int16_t*>(patchPtr + 0);
                patch.originY = *reinterpret_cast<const int16_t*>(patchPtr + 2);
                patch.patch = *reinterpret_cast<const int16_t*>(patchPtr + 4);
                tex.patches.append(patch);
                patchPtr += 10; // Each patch def is 10 bytes
            }

            doomTextures.append(tex);
        }

        // Try to load TEXTURE2 (optional)
        Vector<unsigned char> texture2Data = archiveProvider->readEntryData("TEXTURE2");
        if (texture2Data.getCount() >= 4)
        {
            uint32 count2 = *reinterpret_cast<const uint32*>(texture2Data);
            if (texture2Data.getCount() >= 4 + count2 * 4)
            {
                const uint32* offsets2 = reinterpret_cast<const uint32*>(texture2Data + 4);

                // Parse TEXTURE2 definitions (same format as TEXTURE1)
                for (uint32 i = 0; i < count2; i++)
                {
                    if (offsets2[i] + 22 > texture2Data.getCount())
                        continue;

                    const unsigned char* texPtr = texture2Data + offsets2[i];
                    DoomTexture tex;
                    tex.name = String(reinterpret_cast<const char*>(texPtr), strnlen(reinterpret_cast<const char*>(texPtr), 8));
                    tex.width = *reinterpret_cast<const uint16_t*>(texPtr + 12);
                    tex.height = *reinterpret_cast<const uint16_t*>(texPtr + 14);
                    uint16_t patchCount = *reinterpret_cast<const uint16_t*>(texPtr + 20);

                    const unsigned char* patchPtr = texPtr + 22;

                    for (uint16_t p = 0; p < patchCount && patchPtr + 10 <= texture2Data + texture2Data.getCount(); p++)
                    {
                        DoomPatch patch;
                        patch.originX = *reinterpret_cast<const int16_t*>(patchPtr + 0);
                        patch.originY = *reinterpret_cast<const int16_t*>(patchPtr + 2);
                        patch.patch = *reinterpret_cast<const int16_t*>(patchPtr + 4);
                        tex.patches.append(patch);
                        patchPtr += 10;
                    }

                    doomTextures.append(tex);
                }
            }
        }

        printf("Loaded %zu texture definitions\n", doomTextures.getCount());
        return true;
    }

    GLuint MapView::createPaletteLUT()
    {
        if (paletteLUT)
            return paletteLUT;
        if (!paletteLoaded)
            return 0;

        // Create 256x1 RGB texture from palette
        glGenTextures(1, &paletteLUT);
        glBindTexture(GL_TEXTURE_2D, paletteLUT);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 256, 1, 0, GL_RGB, GL_UNSIGNED_BYTE, palette);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glBindTexture(GL_TEXTURE_2D, 0);

        return paletteLUT;
    }

    GLuint MapView::loadDoomPatch(String const& name, ArchiveProvider* archiveProvider)
    {
        // Try to get the patch data from WAD
        Vector<unsigned char> patchData = archiveProvider->readEntryData(name);
        if (patchData.getCount() < 8)
        {
            return 0; // Patch not found
        }

        // Parse Doom patch format
        uint16_t width = *reinterpret_cast<const uint16_t*>(patchData);
        uint16_t height = *reinterpret_cast<const uint16_t*>(patchData + 2);
        int16_t leftOffset = *reinterpret_cast<const int16_t*>(patchData + 4);
        int16_t topOffset = *reinterpret_cast<const int16_t*>(patchData + 6);
        (void)leftOffset;
        (void)topOffset; // Used for positioning but not needed for simple texture loading

        if (width == 0 || height == 0 || width > 1024 || height > 1024)
            return 0; // Sanity check

        // Column offsets table
        if (patchData.getCount() < 8 + width * 4)
            return 0;
        const uint32* columnOffsets = reinterpret_cast<const uint32*>(patchData + 8);

        // Create RGB image from patch data
        Vector<unsigned char> rgbData(width * height * 3, 0); // Initialize to transparent/black

        for (uint16_t col = 0; col < width; col++)
        {
            uint32 offset = columnOffsets[col];
            if (offset >= patchData.getCount())
                continue;

            const unsigned char* colData = patchData + offset;
            while (colData < patchData + patchData.getCount())
            {
                unsigned char rowStart = *colData++;
                if (rowStart == 0xFF)
                    break; // End of column

                unsigned char pixelCount = *colData++;
                colData++; // Skip unused byte

                for (unsigned char p = 0; p < pixelCount && rowStart + p < height; p++)
                {
                    unsigned char palIndex = *colData++;
                    int pixelIdx = ((rowStart + p) * width + col) * 3;

                    if (pixelIdx + 2 < static_cast<int>(rgbData.getCount()))
                    {
                        rgbData[pixelIdx + 0] = palette[palIndex * 3 + 0];
                        rgbData[pixelIdx + 1] = palette[palIndex * 3 + 1];
                        rgbData[pixelIdx + 2] = palette[palIndex * 3 + 2];
                    }
                }

                colData++; // Skip unused byte
            }
        }

        // Create OpenGL texture
        GLuint texture;
        glGenTextures(1, &texture);
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, width, height, 0, GL_RGB, GL_UNSIGNED_BYTE, rgbData);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST); // Pixel art
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glBindTexture(GL_TEXTURE_2D, 0);

        return texture;
    }

    GLuint MapView::buildCompositeTexture(const DoomTexture& tex, ArchiveProvider* archiveProvider)
    {
        if (tex.width == 0 || tex.height == 0 || tex.width > 1024 || tex.height > 1024)
            return 0;

        // Create canvas for composite texture
        Vector<unsigned char> canvas(tex.width * tex.height * 3, 0); // Black background

        // Composite each patch onto the canvas
        for (const auto& patch : tex.patches)
        {
            if (patch.patch < 0 || patch.patch >= static_cast<int>(patchNames.getCount()))
                continue;

            String patchName = patchNames[patch.patch];

            // Load the patch image data
            Vector<unsigned char> patchData = archiveProvider->readEntryData(patchName);
            if (patchData.getCount() < 8)
                continue;

            uint16_t patchWidth = *reinterpret_cast<const uint16_t*>(patchData);
            uint16_t patchHeight = *reinterpret_cast<const uint16_t*>(patchData + 2);

            if (patchWidth == 0 || patchHeight == 0 || patchData.getCount() < 8 + patchWidth * 4)
                continue;

            const uint32* columnOffsets = reinterpret_cast<const uint32*>(patchData + 8);

            // Composite this patch at the specified position
            for (uint16_t col = 0; col < patchWidth; col++)
            {
                int destCol = patch.originX + col;
                if (destCol < 0 || destCol >= tex.width)
                    continue;

                uint32 offset = columnOffsets[col];
                if (offset >= patchData.getCount())
                    continue;

                const unsigned char* colData = patchData + offset;
                while (colData < patchData + patchData.getCount())
                {
                    unsigned char rowStart = *colData++;

                    if (rowStart == 0xFF)
                        break;

                    unsigned char pixelCount = *colData++;
                    colData++; // Skip unused byte

                    for (unsigned char p = 0; p < pixelCount; p++)
                    {
                        int destRow = patch.originY + rowStart + p;
                        if (destRow >= 0 && destRow < tex.height)
                        {
                            unsigned char palIndex = *colData++;
                            int pixelIdx = (destRow * tex.width + destCol) * 3;

                            if (pixelIdx + 2 < static_cast<int>(canvas.getCount()))
                            {
                                canvas[pixelIdx + 0] = palette[palIndex * 3 + 0];
                                canvas[pixelIdx + 1] = palette[palIndex * 3 + 1];
                                canvas[pixelIdx + 2] = palette[palIndex * 3 + 2];
                            }
                        }
                        else
                        {
                            colData++; // Skip pixel data
                        }
                    }

                    colData++; // Skip unused byte
                }
            }
        }

        // Create OpenGL texture from composite canvas
        GLuint texture;
        glGenTextures(1, &texture);
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, tex.width, tex.height, 0, GL_RGB, GL_UNSIGNED_BYTE, canvas);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glBindTexture(GL_TEXTURE_2D, 0);

        return texture;
    }

    void MapView::renderGrid3D(float viewportWidth, float viewportHeight)
    {
        if (!shaderProgram3D)
            return;

        // Simple grid rendering in world space
        const float GRID_SIZE = 1.0f; // 1 unit spacing in scaled world
        const int GRID_COUNT = 20;    // 20x20 grid
        const float GRID_EXTENT = GRID_SIZE * GRID_COUNT * 0.5f;

        Vector<float> gridVerts;

        // Horizontal lines (along X axis)
        for (int i = 0; i <= GRID_COUNT; i++)
        {
            float z = -GRID_EXTENT + i * GRID_SIZE;
            gridVerts.insert(gridVerts.end(), {-GRID_EXTENT, 0.0f, z, 0, 1, 0, 0.3f, 0.3f, 0.3f, 0, 0});
            gridVerts.insert(gridVerts.end(), {GRID_EXTENT, 0.0f, z, 0, 1, 0, 0.3f, 0.3f, 0.3f, 1, 0});
        }

        // Vertical lines (along Z axis)
        for (int i = 0; i <= GRID_COUNT; i++)
        {
            float x = -GRID_EXTENT + i * GRID_SIZE;
            gridVerts.insert(gridVerts.end(), {x, 0.0f, -GRID_EXTENT, 0, 1, 0, 0.3f, 0.3f, 0.3f, 0, 0});
            gridVerts.insert(gridVerts.end(), {x, 0.0f, GRID_EXTENT, 0, 1, 0, 0.3f, 0.3f, 0.3f, 0, 1});
        }

        if (!gridVerts.isEmpty())
        {
            float MVP[16];
            setupCamera3D(viewportWidth, viewportHeight, MVP);

            glUniformMatrix4fv(glGetUniformLocation(shaderProgram3D, "uMVP"), 1, GL_FALSE, MVP);
            glUniform1i(glGetUniformLocation(shaderProgram3D, "uUseVtxCol"), 1);
            glUniform1i(glGetUniformLocation(shaderProgram3D, "uLit"), 0);

            GLuint tempVAO, tempVBO;
            glGenVertexArrays(1, &tempVAO);
            glGenBuffers(1, &tempVBO);

            glBindVertexArray(tempVAO);
            glBindBuffer(GL_ARRAY_BUFFER, tempVBO);
            glBufferData(GL_ARRAY_BUFFER, gridVerts.getCount() * sizeof(float), gridVerts, GL_STREAM_DRAW);

            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 11 * sizeof(float), (void*)0);
            glEnableVertexAttribArray(0);
            glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 11 * sizeof(float), (void*)(6 * sizeof(float)));
            glEnableVertexAttribArray(1);
            glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, 11 * sizeof(float), (void*)(3 * sizeof(float)));
            glEnableVertexAttribArray(2);
            glVertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, 11 * sizeof(float), (void*)(9 * sizeof(float)));
            glEnableVertexAttribArray(3);

            glDrawArrays(GL_LINES, 0, gridVerts.getCount() / 11);

            glDeleteVertexArrays(1, &tempVAO);
            glDeleteBuffers(1, &tempVBO);
        }
    }

    void MapView::renderBaseLinesToFBO(int width, int height)
    {
        if (!vao || !shaderProgram)
        {
            ensureBuffers();
            createShader();
        }
        updateBuffers();

        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glViewport(0, 0, width, height);
        glDisable(GL_DEPTH_TEST);

        // Compute 2D transform -> NDC
        if (vertices.isEmpty())
        {
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            return;
        }
        int minx = vertices[0].x, maxx = vertices[0].x, miny = vertices[0].y, maxy = vertices[0].y;
        for (auto const& v : vertices)
        {
            minx = std::min<int>(minx, v.x);
            maxx = std::max<int>(maxx, v.x);
            miny = std::min<int>(miny, v.y);
            maxy = std::max<int>(maxy, v.y);
        }
        float cx = (minx + maxx) * 0.5f;
        float cy = (miny + maxy) * 0.5f;
        float sx = zoom * 2.0f / static_cast<float>(width);
        float sy = zoom * 2.0f / static_cast<float>(height);
        // Screen pan to NDC
        float px = (pan.x) * 2.0f / static_cast<float>(width);
        float py = (pan.y) * 2.0f / static_cast<float>(height);

        // Model to NDC: translate(-center) -> scale -> flipY -> translate to screen center -> apply pan
        // 2D affine in mat3
        float mvp[9] = {
            sx, 0, (-cx * sx) + px, 0, -sy, (cy * sy) + py, 0, 0, 1};
        (void)mvp; // Suppress unused warning

        glUseProgram(shaderProgram);
        GLint locCenter = glGetUniformLocation(shaderProgram, "uCenter");
        GLint locPan = glGetUniformLocation(shaderProgram, "uPan");
        GLint locViewport = glGetUniformLocation(shaderProgram, "uViewport");
        GLint locZoom = glGetUniformLocation(shaderProgram, "uZoom");
        GLint locC = glGetUniformLocation(shaderProgram, "uColor");
        glUniform2f(locCenter, cx, cy);
        glUniform2f(locPan, pan.x, pan.y);
        glUniform2f(locViewport, static_cast<float>(width), static_cast<float>(height));
        glUniform1f(locZoom, zoom);
        glUniform4f(locC, 0.78f, 0.78f, 0.78f, 1.0f);

        // Draw simple GL lines using a transient index buffer over the vertex array
        // Build indices (v1, v2) per linedef
        Vector<uint32> inds;
        inds.reserve(linedefs.getCount() * 2);
        for (auto const& ld : linedefs)
        {
            inds.append(ld.v1);
            inds.append(ld.v2);
        }
        GLuint tempEBO = 0;
        glGenBuffers(1, &tempEBO);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glVertexAttribPointer(0, 2, GL_SHORT, GL_FALSE, sizeof(Vertex), (void*)0);
        glEnableVertexAttribArray(0);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, tempEBO);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, inds.getCount() * sizeof(uint32), inds, GL_STREAM_DRAW);
        glDrawElements(GL_LINES, static_cast<GLsizei>(inds.getCount()), GL_UNSIGNED_INT, 0);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
        glBindVertexArray(0);
        glDeleteBuffers(1, &tempEBO);
        glUseProgram(0);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    int MapView::pickLinedefAt(ImVec2 const& mousePos, ImVec2 const& canvasMin, ImVec2 const& size) const
    {
        if (vertices.isEmpty())
            return -1;
        int minx = vertices[0].x, maxx = vertices[0].x, miny = vertices[0].y, maxy = vertices[0].y;
        for (auto const& v : vertices)
        {
            minx = std::min<int>(minx, v.x);
            maxx = std::max<int>(maxx, v.x);
            miny = std::min<int>(miny, v.y);
            maxy = std::max<int>(maxy, v.y);
        }
        ImVec2 center = ImVec2((minx + maxx) * 0.5f, (miny + maxy) * 0.5f);
        auto toScreen = [&](Vertex const& vv) -> ImVec2
        {
            float x = (vv.x - center.x) * zoom + (canvasMin.x + size.x * 0.5f) + pan.x;
            float y = (center.y - vv.y) * zoom + (canvasMin.y + size.y * 0.5f) + pan.y;
            return ImVec2(x, y);
        };
        auto distToSegment = [](ImVec2 p, ImVec2 a, ImVec2 b) -> float
        {
            ImVec2 ab(b.x - a.x, b.y - a.y);
            ImVec2 ap(p.x - a.x, p.y - a.y);
            float ab2 = ab.x * ab.x + ab.y * ab.y;
            float t = (ab2 > 0.0f) ? ((ap.x * ab.x + ap.y * ab.y) / ab2) : 0.0f;
            t = std::clamp(t, 0.0f, 1.0f);
            ImVec2 c(a.x + ab.x * t, a.y + ab.y * t);
            float dx = p.x - c.x, dy = p.y - c.y;
            return std::sqrt(dx * dx + dy * dy);
        };
        int best = -1;
        float bestDist = 6.0f; // pixels
        for (int i = 0; i < static_cast<int>(linedefs.getCount()); ++i)
        {
            auto const& ld = linedefs[static_cast<size_t>(i)];
            if (ld.v1 >= vertices.getCount() || ld.v2 >= vertices.getCount())
                continue;
            ImVec2 a = toScreen(vertices[ld.v1]);
            ImVec2 b = toScreen(vertices[ld.v2]);
            float d = distToSegment(mousePos, a, b);
            if (d < bestDist)
            {
                bestDist = d;
                best = i;
            }
        }
        return best;
    }

    int MapView::pickVertexAt(ImVec2 const& mousePos, ImVec2 const& canvasMin, ImVec2 const& size) const
    {
        if (vertices.isEmpty())
            return -1;
        int minx = vertices[0].x, maxx = vertices[0].x, miny = vertices[0].y, maxy = vertices[0].y;
        for (auto const& v : vertices)
        {
            minx = std::min<int>(minx, v.x);
            maxx = std::max<int>(maxx, v.x);
            miny = std::min<int>(miny, v.y);
            maxy = std::max<int>(maxy, v.y);
        }
        ImVec2 center = ImVec2((minx + maxx) * 0.5f, (miny + maxy) * 0.5f);
        auto toScreen = [&](Vertex const& vv) -> ImVec2
        {
            float x = (vv.x - center.x) * zoom + (canvasMin.x + size.x * 0.5f) + pan.x;
            float y = (center.y - vv.y) * zoom + (canvasMin.y + size.y * 0.5f) + pan.y;
            return ImVec2(x, y);
        };
        int best = -1;
        float bestDist = 6.0f; // pixels
        for (int i = 0; i < static_cast<int>(vertices.getCount()); ++i)
        {
            ImVec2 p = toScreen(vertices[static_cast<size_t>(i)]);
            float dx = mousePos.x - p.x;
            float dy = mousePos.y - p.y;
            float d = std::sqrt(dx * dx + dy * dy);
            if (d < bestDist)
            {
                bestDist = d;
                best = i;
            }
        }
        return best;
    }

    int MapView::pickThingAt(ImVec2 const& mousePos, ImVec2 const& canvasMin, ImVec2 const& size) const
    {
        if (things.isEmpty())
            return -1;
        int minx = vertices.isEmpty() ? 0 : vertices[0].x, maxx = minx, miny = vertices.isEmpty() ? 0 : vertices[0].y, maxy = miny;
        if (!vertices.isEmpty())
        {
            for (auto const& v : vertices)
            {
                minx = std::min<int>(minx, v.x);
                maxx = std::max<int>(maxx, v.x);
                miny = std::min<int>(miny, v.y);
                maxy = std::max<int>(maxy, v.y);
            }
        }
        ImVec2 center = ImVec2((minx + maxx) * 0.5f, (miny + maxy) * 0.5f);
        auto toScreen = [&](Thing const& t) -> ImVec2
        {
            float x = (t.x - center.x) * zoom + (canvasMin.x + size.x * 0.5f) + pan.x;
            float y = (center.y - t.y) * zoom + (canvasMin.y + size.y * 0.5f) + pan.y;
            return ImVec2(x, y);
        };
        int best = -1;
        float bestDist = 8.0f;
        for (int i = 0; i < static_cast<int>(things.getCount()); ++i)
        {
            ImVec2 p = toScreen(things[static_cast<size_t>(i)]);
            float dx = mousePos.x - p.x;
            float dy = mousePos.y - p.y;
            float d = std::sqrt(dx * dx + dy * dy);
            if (d < bestDist)
            {
                bestDist = d;
                best = i;
            }
        }
        return best;
    }

    void MapView::renderDetailsPanel()
    {
        if (!showDetailsPanel)
            return;
        ImGui::setNextWindowClass(&windowClass);
        ImGui::setNextWindowDockID(rightDockId, ImGui::Cond::FirstUseEver);
        String const winName = String("") + "📰 Details###" + getId() + ":details";
        if (ImGui::begin(winName, &showDetailsPanel, ImGui::WindowFlags::NoCollapse))
        {
            // Inspector table with alternating rows similar to HexView
            ImGuiTableFlags const tf = ImGui::TableFlags::RowBg | ImGui::TableFlags::BordersInnerV | ImGui::TableFlags::SizingStretchSame;
            if (ImGui::beginTable("InspectorTable", 2, tf))
            {
                ImGui::tableSetupColumn("Property", ImGui::TableColumnFlags::WidthFixed, 160.0f);
                ImGui::tableSetupColumn("Value", ImGui::TableColumnFlags::WidthStretch);
                auto prop = [&](char const* name, auto const& fmt, auto const&... args)
                {
                    ImGui::tableNextRow();
                    ImGui::tableSetColumnIndex(0);
                    ImGui::text(name);
                    ImGui::tableSetColumnIndex(1);
                    ImGui::text(fmt, args...);
                };
                if (!selectedVertices.isEmpty())
                {
                    if (selectedVertices.getCount() == 1)
                    {
                        int idx = selectedVertices[0];
                        if (idx >= 0 && idx < static_cast<int>(vertices.getCount()))
                        {
                            Vertex const& v = vertices[static_cast<size_t>(idx)];
                            prop("Type", "%s", "Vertex");
                            prop("Index", "%d", idx);
                            prop("X", "%d", v.x);
                            prop("Y", "%d", v.y);
                        }
                    }
                    else
                    {
                        prop("Vertices", "%zu selected", selectedVertices.getCount());
                    }
                }
                else if (!selectedLinedefs.isEmpty())
                {
                    if (selectedLinedefs.getCount() == 1)
                    {
                        int idx = selectedLinedefs[0];
                        if (idx >= 0 && idx < static_cast<int>(linedefs.getCount()))
                        {
                            Linedef const& ld = linedefs[static_cast<size_t>(idx)];
                            prop("Type", "%s", "Linedef");
                            prop("Index", "%d", idx);
                            // V1 node
                            ImGui::tableNextRow();
                            ImGui::tableSetColumnIndex(0);
                            bool openV1 = ImGui::treeNodeEx("V1", ImGui::TreeNodeFlags::SpanFullWidth | ImGui::TreeNodeFlags::DefaultOpen);
                            ImGui::tableSetColumnIndex(1);
                            ImGui::text("%u", ld.v1);

                            if (openV1)
                            {
                                if (ld.v1 < vertices.getCount())
                                {
                                    prop("X", "%d", vertices[ld.v1].x);
                                    prop("Y", "%d", vertices[ld.v1].y);
                                }
                                ImGui::TreePop();
                            }
                            // V2 node
                            ImGui::tableNextRow();
                            ImGui::tableSetColumnIndex(0);
                            bool openV2 = ImGui::treeNodeEx("V2", ImGui::TreeNodeFlags::SpanFullWidth | ImGui::TreeNodeFlags::DefaultOpen);
                            ImGui::tableSetColumnIndex(1);
                            ImGui::text("%u", ld.v2);

                            if (openV2)
                            {
                                if (ld.v2 < vertices.getCount())
                                {
                                    prop("X", "%d", vertices[ld.v2].x);
                                    prop("Y", "%d", vertices[ld.v2].y);
                                }
                                ImGui::TreePop();
                            }
                            prop("Flags", "%u", ld.flags);
                            prop("Special", "%u", ld.special);
                            prop("Tag", "%u", ld.tag);
                            // Front (right) sidedef group
                            ImGui::tableNextRow();
                            ImGui::tableSetColumnIndex(0);
                            bool openFront = ImGui::treeNodeEx("Front Sidedef", ImGui::TreeNodeFlags::SpanFullWidth | ImGui::TreeNodeFlags::DefaultOpen);
                            ImGui::tableSetColumnIndex(1);

                            if (openFront)
                            {
                                if (ld.right >= 0 && ld.right < static_cast<int>(sidedefs.getCount()))
                                {
                                    Sidedef const& s = sidedefs[static_cast<size_t>(ld.right)];
                                    prop("Index", "%d", ld.right);
                                    prop("X Off", "%d", s.xoff);
                                    prop("Y Off", "%d", s.yoff);
                                    // Upper with thumbnail when possible
                                    {
                                        ImGui::tableNextRow();
                                        ImGui::tableSetColumnIndex(0);
                                        ImGui::text("Upper");
                                        ImGui::tableSetColumnIndex(1);
                                        String name = s.upper;
                                        GLuint thumbTex = 0;
                                        String archive, entry;
                                        if (splitArchivePath(documentPath, archive, entry))
                                        {
                                            Provider* base = extensionService ? extensionService->getProviderForFile(archive, "archive") : nullptr;
                                            auto* ap = dynamic_cast<ArchiveProvider*>(base);
                                            if (ap && ap->openArchive(archive))
                                                thumbTex = getWallTexture(name, ap);
                                        }
                                        if (thumbTex)
                                        {
                                            ImGui::Image(reinterpret_cast<void*>(static_cast<intptr_t>(thumbTex)), ImVec2(64, 64));
                                            ImGui::sameLine();
                                        }
                                        ImGui::text(name);
                                    }
                                    // Lower with thumbnail when possible
                                    {
                                        ImGui::tableNextRow();
                                        ImGui::tableSetColumnIndex(0);
                                        ImGui::text("Lower");
                                        ImGui::tableSetColumnIndex(1);
                                        String name = s.lower;
                                        GLuint thumbTex = 0;
                                        String archive, entry;
                                        if (splitArchivePath(documentPath, archive, entry))
                                        {
                                            Provider* base = extensionService ? extensionService->getProviderForFile(archive, "archive") : nullptr;
                                            auto* ap = dynamic_cast<ArchiveProvider*>(base);
                                            if (ap && ap->openArchive(archive))
                                                thumbTex = getWallTexture(name, ap);
                                        }
                                        if (thumbTex)
                                        {
                                            ImGui::Image(reinterpret_cast<void*>(static_cast<intptr_t>(thumbTex)), ImVec2(64, 64));
                                            ImGui::sameLine();
                                        }
                                        ImGui::text(name);
                                    }
                                    // Middle with thumbnail when possible
                                    {
                                        ImGui::tableNextRow();
                                        ImGui::tableSetColumnIndex(0);
                                        ImGui::text("Middle");
                                        ImGui::tableSetColumnIndex(1);
                                        String name = s.middle;
                                        GLuint thumbTex = 0;
                                        String archive, entry;
                                        if (splitArchivePath(documentPath, archive, entry))
                                        {
                                            Provider* base = extensionService ? extensionService->getProviderForFile(archive, "archive") : nullptr;
                                            auto* ap = dynamic_cast<ArchiveProvider*>(base);
                                            if (ap && ap->openArchive(archive))
                                                thumbTex = getWallTexture(name, ap);
                                        }
                                        if (thumbTex)
                                        {
                                            ImGui::Image(reinterpret_cast<void*>(static_cast<intptr_t>(thumbTex)), ImVec2(64, 64));
                                            ImGui::sameLine();
                                        }
                                        ImGui::text(name);
                                    }
                                    prop("Sector", "%d", s.sector);
                                }
                                else
                                {
                                    ImGui::textDisabled("None");
                                }
                                ImGui::TreePop();
                            }
                            // Back (left) sidedef group
                            ImGui::tableNextRow();
                            ImGui::tableSetColumnIndex(0);
                            bool openBack = ImGui::treeNodeEx("Back Sidedef", ImGui::TreeNodeFlags::SpanFullWidth | ImGui::TreeNodeFlags::DefaultOpen);
                            ImGui::tableSetColumnIndex(1);

                            if (openBack)
                            {
                                if (ld.left >= 0 && ld.left < static_cast<int>(sidedefs.getCount()))
                                {
                                    Sidedef const& s = sidedefs[static_cast<size_t>(ld.left)];
                                    prop("Index", "%d", ld.left);
                                    prop("X Off", "%d", s.xoff);
                                    prop("Y Off", "%d", s.yoff);
                                    // Upper with thumbnail when possible
                                    {
                                        ImGui::tableNextRow();
                                        ImGui::tableSetColumnIndex(0);
                                        ImGui::text("Upper");
                                        ImGui::tableSetColumnIndex(1);
                                        String name = s.upper;
                                        GLuint thumbTex = 0;
                                        String archive, entry;
                                        if (splitArchivePath(documentPath, archive, entry))
                                        {
                                            Provider* base = extensionService ? extensionService->getProviderForFile(archive, "archive") : nullptr;
                                            auto* ap = dynamic_cast<ArchiveProvider*>(base);
                                            if (ap && ap->openArchive(archive))
                                                thumbTex = getWallTexture(name, ap);
                                        }
                                        if (thumbTex)
                                        {
                                            ImGui::Image(reinterpret_cast<void*>(static_cast<intptr_t>(thumbTex)), ImVec2(64, 64));
                                            ImGui::sameLine();
                                        }
                                        ImGui::text(name);
                                    }
                                    // Lower with thumbnail when possible
                                    {
                                        ImGui::tableNextRow();
                                        ImGui::tableSetColumnIndex(0);
                                        ImGui::text("Lower");
                                        ImGui::tableSetColumnIndex(1);
                                        String name = s.lower;
                                        GLuint thumbTex = 0;
                                        String archive, entry;
                                        if (splitArchivePath(documentPath, archive, entry))
                                        {
                                            Provider* base = extensionService ? extensionService->getProviderForFile(archive, "archive") : nullptr;
                                            auto* ap = dynamic_cast<ArchiveProvider*>(base);
                                            if (ap && ap->openArchive(archive))
                                                thumbTex = getWallTexture(name, ap);
                                        }
                                        if (thumbTex)
                                        {
                                            ImGui::Image(reinterpret_cast<void*>(static_cast<intptr_t>(thumbTex)), ImVec2(64, 64));
                                            ImGui::sameLine();
                                        }
                                        ImGui::text(name);
                                    }
                                    // Middle with thumbnail when possible
                                    {
                                        ImGui::tableNextRow();
                                        ImGui::tableSetColumnIndex(0);
                                        ImGui::text("Middle");
                                        ImGui::tableSetColumnIndex(1);
                                        String name = s.middle;
                                        GLuint thumbTex = 0;
                                        String archive, entry;
                                        if (splitArchivePath(documentPath, archive, entry))
                                        {
                                            Provider* base = extensionService ? extensionService->getProviderForFile(archive, "archive") : nullptr;
                                            auto* ap = dynamic_cast<ArchiveProvider*>(base);
                                            if (ap && ap->openArchive(archive))
                                                thumbTex = getWallTexture(name, ap);
                                        }
                                        if (thumbTex)
                                        {
                                            ImGui::Image(reinterpret_cast<void*>(static_cast<intptr_t>(thumbTex)), ImVec2(64, 64));
                                            ImGui::sameLine();
                                        }
                                        ImGui::text(name);
                                    }
                                    prop("Sector", "%d", s.sector);
                                }
                                else
                                {
                                    ImGui::textDisabled("None");
                                }
                                ImGui::TreePop();
                            }
                        }
                    }
                    else
                    {
                        prop("Linedefs", "%zu selected", selectedLinedefs.getCount());
                    }
                }
                else if (!selectedSidedefs.isEmpty())
                {
                    if (selectedSidedefs.getCount() == 1)
                    {
                        int idx = selectedSidedefs[0];
                        if (idx >= 0 && idx < static_cast<int>(sidedefs.getCount()))
                        {
                            Sidedef const& s = sidedefs[static_cast<size_t>(idx)];
                            prop("Type", "%s", "Sidedef");
                            prop("Index", "%d", idx);
                            prop("X Off", "%d", s.xoff);
                            prop("Y Off", "%d", s.yoff);
                            // Upper with thumbnail when possible
                            {
                                ImGui::tableNextRow();
                                ImGui::tableSetColumnIndex(0);
                                ImGui::text("Upper");
                                ImGui::tableSetColumnIndex(1);
                                String name = s.upper;
                                GLuint thumbTex = 0;
                                String archive, entry;
                                if (splitArchivePath(documentPath, archive, entry))
                                {
                                    Provider* base = extensionService ? extensionService->getProviderForFile(archive, "archive") : nullptr;
                                    auto* ap = dynamic_cast<ArchiveProvider*>(base);
                                    if (ap && ap->openArchive(archive))
                                    {
                                        thumbTex = getWallTexture(name, ap);
                                    }
                                }
                                if (thumbTex)
                                {
                                    ImGui::Image(reinterpret_cast<void*>(static_cast<intptr_t>(thumbTex)), ImVec2(64, 64));
                                    ImGui::sameLine();
                                }
                                ImGui::text(name);
                            }
                            // Lower with thumbnail when possible
                            {
                                ImGui::tableNextRow();
                                ImGui::tableSetColumnIndex(0);
                                ImGui::text("Lower");
                                ImGui::tableSetColumnIndex(1);
                                String name = s.lower;
                                GLuint thumbTex = 0;
                                String archive, entry;
                                if (splitArchivePath(documentPath, archive, entry))
                                {
                                    Provider* base = extensionService ? extensionService->getProviderForFile(archive, "archive") : nullptr;
                                    auto* ap = dynamic_cast<ArchiveProvider*>(base);
                                    if (ap && ap->openArchive(archive))
                                    {
                                        thumbTex = getWallTexture(name, ap);
                                    }
                                }
                                if (thumbTex)
                                {
                                    ImGui::Image(reinterpret_cast<void*>(static_cast<intptr_t>(thumbTex)), ImVec2(64, 64));
                                    ImGui::sameLine();
                                }
                                ImGui::text(name);
                            }
                            // Middle with thumbnail when possible
                            {
                                ImGui::tableNextRow();
                                ImGui::tableSetColumnIndex(0);
                                ImGui::text("Middle");
                                ImGui::tableSetColumnIndex(1);
                                String name = s.middle;
                                GLuint thumbTex = 0;
                                String archive, entry;
                                if (splitArchivePath(documentPath, archive, entry))
                                {
                                    Provider* base = extensionService ? extensionService->getProviderForFile(archive, "archive") : nullptr;
                                    auto* ap = dynamic_cast<ArchiveProvider*>(base);
                                    if (ap && ap->openArchive(archive))
                                    {
                                        thumbTex = getWallTexture(name, ap);
                                    }
                                }
                                if (thumbTex)
                                {
                                    ImGui::Image(reinterpret_cast<void*>(static_cast<intptr_t>(thumbTex)), ImVec2(64, 64));
                                    ImGui::sameLine();
                                }
                                ImGui::text(name);
                            }
                            prop("Sector", "%d", s.sector);
                        }
                    }
                    else
                    {
                        prop("Sidedefs", "%zu selected", selectedSidedefs.getCount());
                    }
                }
                else if (!selectedSectors.isEmpty())
                {
                    if (selectedSectors.getCount() == 1)
                    {
                        int idx = selectedSectors[0];
                        if (idx >= 0 && idx < static_cast<int>(sectors.getCount()))
                        {
                            Sector const& s = sectors[static_cast<size_t>(idx)];
                            prop("Type", "%s", "Sector");
                            prop("Index", "%d", idx);
                            prop("Floor", "%d", s.floorHeight);
                            prop("Ceiling", "%d", s.ceilingHeight);
                            // Floor tex with preview (bigger thumbnail, left of name)
                            {
                                ImGui::tableNextRow();
                                ImGui::tableSetColumnIndex(0);
                                ImGui::text("Floor Tex");
                                ImGui::tableSetColumnIndex(1);
                                String name = s.floorTex;
                                GLuint thumbTex = 0;
                                // Try 32x32 preview
                                String archive, entry;
                                if (splitArchivePath(documentPath, archive, entry))
                                {
                                    Provider* base = extensionService ? extensionService->getProviderForFile(archive, "archive") : nullptr;
                                    auto* ap = dynamic_cast<ArchiveProvider*>(base);
                                    if (ap && ap->openArchive(archive))
                                    {
                                        thumbTex = getFlatTexture(name, ap);
                                    }
                                }
                                if (thumbTex)
                                {
                                    ImGui::Image(reinterpret_cast<void*>(static_cast<intptr_t>(thumbTex)), ImVec2(64, 64));
                                    ImGui::sameLine();
                                }
                                ImGui::text(name);
                            }
                            // Ceiling tex with preview (bigger thumbnail, left of name)
                            {
                                ImGui::tableNextRow();
                                ImGui::tableSetColumnIndex(0);
                                ImGui::text("Ceil Tex");
                                ImGui::tableSetColumnIndex(1);
                                String name = s.ceilTex;
                                GLuint thumbTex = 0;
                                String archive, entry;
                                if (splitArchivePath(documentPath, archive, entry))
                                {
                                    Provider* base = extensionService ? extensionService->getProviderForFile(archive, "archive") : nullptr;
                                    auto* ap = dynamic_cast<ArchiveProvider*>(base);
                                    if (ap && ap->openArchive(archive))
                                    {
                                        thumbTex = getFlatTexture(name, ap);
                                    }
                                }
                                if (thumbTex)
                                {
                                    ImGui::Image(reinterpret_cast<void*>(static_cast<intptr_t>(thumbTex)), ImVec2(64, 64));
                                    ImGui::sameLine();
                                }
                                ImGui::text(name);
                            }
                            prop("Light", "%d", s.light);
                            prop("Special", "%d", s.special);
                            prop("Tag", "%d", s.tag);
                        }
                    }
                    else
                    {
                        prop("Sectors", "%zu selected", selectedSectors.getCount());
                    }
                }
                else if (!selectedThings.isEmpty())
                {
                    if (selectedThings.getCount() == 1)
                    {
                        int idx = selectedThings[0];
                        if (idx >= 0 && idx < static_cast<int>(things.getCount()))
                        {
                            Thing const& t = things[static_cast<size_t>(idx)];
                            prop("Type", "%s", "Thing");
                            prop("Index", "%d", idx);
                            prop("X", "%d", t.x);
                            prop("Y", "%d", t.y);
                            prop("Angle", "%d", t.angle);
                            prop("Type", "%d", t.type);
                            prop("Flags", "%d", t.flags);
                            // Thumbnail placeholder (could be sprite in future)
                            ImGui::tableNextRow();
                            ImGui::tableSetColumnIndex(0);
                            ImGui::text("Preview");
                            ImGui::tableSetColumnIndex(1);
                            ImGui::textDisabled("(no sprite)");
                        }
                    }
                    else
                    {
                        prop("Things", "%zu selected", selectedThings.getCount());
                    }
                }
                else
                {
                    ImGui::textDisabled("No selection");
                }
                ImGui::endTable();
            }
        }
        ImGui::end();
    }

    void MapView::renderScenePanel()
    {
        if (!showScenePanel)
            return;
        ImGui::setNextWindowClass(&windowClass);
        ImGui::setNextWindowDockID(leftDockId, ImGui::Cond::FirstUseEver);
        String const winName = String("") + "🧭 Scene###" + getId() + ":scene";
        if (ImGui::begin(winName, &showScenePanel, ImGui::WindowFlags::NoCollapse | ImGui::WindowFlags::NoScrollWithMouse))
        {
            // Non-scrolling header
            ImGui::textDisabled("Map items");
            ImGui::separator();
            int cat = static_cast<int>(sceneCategory);
            ImGui::setNextItemWidth(-FLT_MIN);
            if (ImGui::beginCombo("##SceneCategory", (sceneCategory == SceneCategory::Vertices ? "Vertices" : sceneCategory == SceneCategory::Linedefs ? "Linedefs"
                                                                                                          : sceneCategory == SceneCategory::Sidedefs   ? "Sidedefs"
                                                                                                          : sceneCategory == SceneCategory::Sectors    ? "Sectors"
                                                                                                                                                       : "Things")))
            {
                auto item = [&](char const* name, int val)
                {
                    bool sel = (cat == val);

                    if (ImGui::selectable(name, sel))
                    {
                        cat = val;
                    }

                    if (sel)
                        ImGui::setItemDefaultFocus();
                };
                item("Vertices", 0);
                item("Linedefs", 1);
                item("Sidedefs", 2);
                item("Sectors", 3);
                item("Things", 4);
                ImGui::endCombo();
            }
            sceneCategory = static_cast<SceneCategory>(cat);
            ImGui::separator();
            ImGui::beginChild("SceneList", ImVec2(0, 0), ImGui::ChildFlags::None, ImGui::WindowFlags::HorizontalScrollbar);
            if (sceneCategory == SceneCategory::Vertices)
            {
                for (int i = 0; i < static_cast<int>(vertices.getCount()); ++i)
                {
                    bool selected = (std::find(selectedVertices.begin(), selectedVertices.end(), i) != selectedVertices.end());

                    if (ImGui::selectable((String("Vertex ") + StringUtilities::toString(i)), selected))
                    {
                        selectedLinedefs.removeAll();
                        selectedSidedefs.removeAll();
                        selectedSectors.removeAll();
                        selectedThings.removeAll();
                        selectedVertices.removeAll();
                        selectedVertices.append(i);
                        requestFocus2D = true;
                    }
                }
            }
            else if (sceneCategory == SceneCategory::Linedefs)
            {
                for (int i = 0; i < static_cast<int>(linedefs.getCount()); ++i)
                {
                    bool selected = (std::find(selectedLinedefs.begin(), selectedLinedefs.end(), i) != selectedLinedefs.end());

                    if (ImGui::selectable((String("Linedef ") + StringUtilities::toString(i)), selected))
                    {
                        selectedVertices.removeAll();
                        selectedSidedefs.removeAll();
                        selectedSectors.removeAll();
                        selectedThings.removeAll();
                        selectedLinedefs.removeAll();
                        selectedLinedefs.append(i);
                        requestFocus2D = true;
                    }
                }
            }
            else if (sceneCategory == SceneCategory::Sidedefs)
            {
                for (int i = 0; i < static_cast<int>(sidedefs.getCount()); ++i)
                {
                    bool selected = (std::find(selectedSidedefs.begin(), selectedSidedefs.end(), i) != selectedSidedefs.end());

                    if (ImGui::selectable((String("Sidedef ") + StringUtilities::toString(i)), selected))
                    {
                        selectedVertices.removeAll();
                        selectedLinedefs.removeAll();
                        selectedSectors.removeAll();
                        selectedThings.removeAll();
                        selectedSidedefs.removeAll();
                        selectedSidedefs.append(i);
                    }
                }
            }
            else if (sceneCategory == SceneCategory::Sectors)
            {
                for (int i = 0; i < static_cast<int>(sectors.getCount()); ++i)
                {
                    bool selected = (std::find(selectedSectors.begin(), selectedSectors.end(), i) != selectedSectors.end());

                    if (ImGui::selectable((String("Sector ") + StringUtilities::toString(i)), selected))
                    {
                        selectedVertices.removeAll();
                        selectedLinedefs.removeAll();
                        selectedSidedefs.removeAll();
                        selectedSectors.removeAll();
                        selectedSectors.append(i);
                    }
                }
            }
            else if (sceneCategory == SceneCategory::Things)
            {
                for (int i = 0; i < static_cast<int>(things.getCount()); ++i)
                {
                    bool selected = (std::find(selectedThings.begin(), selectedThings.end(), i) != selectedThings.end());

                    if (ImGui::selectable((String("Thing ") + StringUtilities::toString(i)), selected))
                    {
                        selectedVertices.removeAll();
                        selectedLinedefs.removeAll();
                        selectedSidedefs.removeAll();
                        selectedSectors.removeAll();
                        selectedThings.removeAll();
                        selectedThings.append(i);
                    }
                }
            }
            ImGui::endChild();
        }
        ImGui::end();
    }
}
