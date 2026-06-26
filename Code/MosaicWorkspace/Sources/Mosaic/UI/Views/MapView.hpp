#pragma once

#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/Extensions/ExtensionService.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Providers/ArchiveProvider.hpp"
#include "Mosaic/UI/View.hpp"

namespace Mosaic
{
    class MapView final : public DocumentView
    {
    private:
        ExtensionService* extensionService = nullptr;

        struct Vertex
        {
            int16_t x;
            int16_t y;
        };
        struct Linedef
        {
            uint16_t v1;
            uint16_t v2;
            uint16_t flags;
            uint16_t special;
            uint16_t tag;
            int16_t right;
            int16_t left;
        };
        struct Sidedef
        {
            int16_t xoff;
            int16_t yoff;
            String upper;
            String lower;
            String middle;
            int16_t sector;
        };
        struct Sector
        {
            int16_t floorHeight;
            int16_t ceilingHeight;
            String floorTex;
            String ceilTex;
            int16_t light;
            int16_t special;
            int16_t tag;
        };
        struct Thing
        {
            int16_t x;
            int16_t y;
            int16_t angle;
            int16_t type;
            int16_t flags;
        };
        Vector<Vertex> vertices;
        Vector<Linedef> linedefs;
        Vector<Sidedef> sidedefs;
        Vector<Sector> sectors;
        Vector<Thing> things;

        // View state
        float zoom = 1.0f;
        ImVec2 pan = ImVec2(0, 0);
        // bool panning = false; // Currently unused
        ImVec2 lastMouse;

        enum class FillMode
        {
            None = 0,
            Floor = 1,
            Ceiling = 2
        };
        FillMode fillMode = FillMode::None;

        // Selection
        Vector<int> selectedLinedefs;
        Vector<int> selectedVertices;
        Vector<int> selectedSidedefs;
        Vector<int> selectedSectors;
        Vector<int> selectedThings;
        int hoveredLinedef = -1;
        int hoveredVertex = -1;
        int hoveredThing = -1;

        // Docking
        ImGuiWindowClass windowClass{};
        bool windowClassInitialized = false;
        ImGuiID dockSpaceId = 0;
        ImGuiID leftDockId = 0;    // Scene
        ImGuiID rightDockId = 0;   // Details
        ImGuiID centerDockId = 0;  // 2D/3D tabs
        bool dockingInitialized = false;
        bool showScenePanel = true;
        bool showDetailsPanel = true;
        bool show2DTab = true;
        bool show3DTab = true;
        bool requestFocus2D = false;
        bool requestFocus3D = false;
        bool autoFitApplied = false;
        bool autoFit3DApplied = false;

        enum class SceneCategory
        {
            Vertices = 0,
            Linedefs = 1,
            Sidedefs = 2,
            Sectors = 3,
            Things = 4
        };
        SceneCategory sceneCategory = SceneCategory::Linedefs;

    public:
        MapView(, ExtensionService* extensions)
            : DocumentView(id, "Map", "🗺")
            , extensionService(extensions)
        {
        }

        bool initialize() override;
        void render() override;

        void onFocus() override
        {
            requestFocus2D = true;
        }

    private:
        bool loadMap();
        static bool splitArchivePath(String const& path, String& outArchive, String& outEntry);
        void setupDockspace();
        void renderVisibilityToolBar();
        void ensureWindowClass();
        void renderToolbar();
        void render3DToolBar();
        void render2DView();
        void render3DView();
        void renderDetailsPanel();
        void renderScenePanel();
        int pickLinedefAt(ImVec2 const& mousePos, ImVec2 const& canvasMin, ImVec2 const& size) const;
        int pickVertexAt(ImVec2 const& mousePos, ImVec2 const& canvasMin, ImVec2 const& size) const;
        int pickThingAt(ImVec2 const& mousePos, ImVec2 const& canvasMin, ImVec2 const& size) const;

        // OpenGL resources for 2D render target and geometry
        bool glReady = false;
        GLuint vao = 0, vbo = 0;  // kept for potential future use
        GLuint shaderProgram = 0;
        GLuint shaderProgramNdc = 0;  // passthrough for pre-transformed NDC quads
        GLuint shaderProgramTex = 0;  // textured floors/ceilings
        GLuint fbo = 0, colorTex = 0;
        int fbWidth = 0, fbHeight = 0;
        // 3D resources
        GLuint fbo3D = 0, colorTex3D = 0, depthRbo3D = 0;
        int fb3DWidth = 0, fb3DHeight = 0;
        GLuint shaderProgram3D = 0;

        // Efficient 3D geometry resources (like SceneView)
        GLuint vao3D = 0, vbo3D = 0, ebo3D = 0;
        size_t wallVertexCount = 0;
        size_t wallIndexCount = 0;
        bool geometry3DDirty = true;

        // Doom assets: palette and texture cache
        bool paletteLoaded = false;
        unsigned char palette[256 * 3] = {0};
        GLuint paletteLUT = 0;  // 256x1 RGB texture for palette lookup
        HashMap<String, GLuint> flatNameToTexture;
        HashMap<String, GLuint> wallNameToTexture;
        Vector<String> patchNames;  // PNAMES lump data

        // Doom texture structures
        struct DoomPatch
        {
            int16_t originX, originY;
            int16_t patch;
        };
        struct DoomTexture
        {
            String name;
            uint16_t width, height;
            Vector<DoomPatch> patches;
        };
        Vector<DoomTexture> doomTextures;

        void ensureGL();
        void destroyGL();
        bool createShader();
        bool createNdcShader();
        bool createTextureShader();
        bool createShader3D();
        void ensureBuffers();
        void updateBuffers();
        void ensure3DBuffers();
        void update3DGeometry();
        void setupCamera3D(float viewportWidth, float viewportHeight, float* outMVP) const;
        void renderGrid3D(float viewportWidth, float viewportHeight);
        void ensureRenderTarget(int width, int height);
        void ensureRenderTarget3D(int width, int height);
        bool ensurePalette(ArchiveProvider* archiveProvider);
        bool loadPatchNames(ArchiveProvider* archiveProvider);
        bool loadTextureDefinitions(ArchiveProvider* archiveProvider);
        GLuint createPaletteLUT();
        GLuint getFlatTexture(String const& name, ArchiveProvider* archiveProvider);
        GLuint getWallTexture(String const& name, ArchiveProvider* archiveProvider);
        GLuint loadDoomPatch(String const& name, ArchiveProvider* archiveProvider);
        GLuint buildCompositeTexture(const DoomTexture& tex, ArchiveProvider* archiveProvider);
        void renderBaseLinesToFBO(int width, int height);
        void renderSectorFlatsToFBO(int width, int height);
        void renderHighlightsToFBO(int width, int height);
        void renderVerticesToFBO(int width, int height);
        void renderThingsToFBO(int width, int height);

        // Professional 3D editor state
        enum class CameraMode
        {
            Turntable,
            Fly
        };
        enum class ViewMode
        {
            Colors,
            Texture,
            LineOverlay
        };

        CameraMode cameraMode = CameraMode::Turntable;
        ViewMode viewMode = ViewMode::Colors;

        // Camera state
        float cameraYaw = 0.6f;    // radians
        float cameraPitch = 0.6f;  // radians
        float cameraDistance = 1024.0f;
        float cameraFovYDegrees = 60.0f;

        // Fly mode camera position (world space)
        float cameraX = 0.0f, cameraY = 0.0f, cameraZ = 0.0f;

        // Rendering options
        bool showGrid3D = true;
        bool showWireframe = false;
        bool enableLighting = true;
        float lineOverlayAlpha = 0.7f;

        // Mac trackpad gesture state
        // bool isTrackpadGesture = false; // Currently unused
        // float trackpadScale = 1.0f; // Currently unused
        ImVec2 trackpadRotation = ImVec2(0, 0);

        ImVec2 mapCenter2D = ImVec2(0, 0);
    };
}
