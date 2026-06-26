#pragma once

#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/Network/HttpClient.hpp"
#include "Mosaic/UI/DropdownSearchBox.hpp"
#include "Mosaic/UI/ImageCache.hpp"
#include "Mosaic/UI/ToolView.hpp"

#include <array>
#include <future>
#include <map>

namespace Mosaic
{
    struct Vec3
    {
        float x, y, z;
    };
    struct Quat
    {
        float x, y, z, w;
    };

    class EarthView final : public UI::ToolView
    {
    private:
        // Image cache for texture loading
        std::unique_ptr<ImageCache> imageCache;

        // OpenGL resources
        bool glReady = false;
        GLuint shaderProgram = 0;
        GLuint vao = 0;
        GLuint vbo = 0;
        GLuint ebo = 0;
        GLuint earthTexture = 0;  // Earth surface texture
        // Skybox resources
        GLuint skyboxShaderProgram = 0;
        GLuint skyboxVao = 0;
        GLuint skyboxVbo = 0;
        GLuint starsTexture = 0;  // Starfield background
        // Marker resources
        GLuint markerShaderProgram = 0;
        GLuint marker3DShaderProgram = 0;
        // Billboard (legacy)
        GLuint markerVao = 0;
        GLuint markerVbo = 0;
        // 3D sphere marker
        GLuint markerSphereVao = 0;
        GLuint markerSphereVbo = 0;
        GLuint markerSphereEbo = 0;
        size_t markerSphereIndexCount = 0;
        bool hasMarker = false;
        Vec3 markerWorldPos{0.0f, 0.0f, 0.0f};

        // Framebuffer for off-screen rendering
        GLuint framebuffer = 0;
        GLuint colorTexture = 0;
        GLuint depthBuffer = 0;
        int framebufferWidth = 0;
        int framebufferHeight = 0;

        // Sphere geometry
        Vector<float> vertices;
        Vector<unsigned int> indices;
        size_t indexCount = 0;

        // Settings (loaded from ExtensionSettings)
        float sphereRadius = 1.0f;
        int sphereStacks = 30;
        int sphereSlices = 30;

        // Professional camera system (like Xcode Scene Kit)
        enum class CameraMode
        {
            Fly,        // Free 6DOF navigation
            Turntable,  // Orbit around target (default)
            Pan,        // Move parallel to view plane
            Truck       // Dolly in/out along view direction
        };

        CameraMode currentCameraMode = CameraMode::Turntable;

        // Camera state

        // Turntable mode (orbit)
        Vec3 orbitTarget = {0.0f, 0.0f, 0.0f};  // What we orbit around
        float orbitDistance = 3.0f;
        float orbitYaw = 0.0f;
        float orbitPitch = 0.0f;

        // Fly mode (free camera)
        Vec3 flyPosition = {0.0f, 0.0f, 3.0f};
        Quat flyRotation = {0.0f, 0.0f, 0.0f, 1.0f};

        // Pan/Truck shared state
        Vec3 panTruckPosition = {0.0f, 0.0f, 3.0f};
        Vec3 panTruckTarget = {0.0f, 0.0f, 0.0f};

        // Input tracking
        bool isDragging = false;
        bool isMiddleDragging = false;  // Middle mouse for pan
        bool isRightDragging = false;   // Right mouse for truck
        ImVec2 lastMousePos{0.0f, 0.0f};

        // Inertia settings and transient state
        bool enableInertia = false;             // Whether camera inertia is enabled
        float inertiaDamping = 0.85f;           // 0..1, higher = more damping
        float inertiaStrength = 1.0f;           // Scales input to velocity
        float orbitYawVelocity = 0.0f;          // Yaw angular velocity
        float orbitPitchVelocity = 0.0f;        // Pitch angular velocity
        Vec3 flyVelocity = {0.0f, 0.0f, 0.0f};  // Fly movement velocity in world space

        // Turntable rotation focus (animate yaw/pitch only; do not change distance or target)
        bool focusRotateActive = false;
        double focusRotateStartTime = 0.0;
        float focusRotateDuration = 0.6f;  // seconds
        float focusStartYaw = 0.0f;
        float focusEndYaw = 0.0f;
        float focusStartPitch = 0.0f;
        float focusEndPitch = 0.0f;

        // City search (OpenStreetMap Nominatim)
        UI::DropdownSearchBox citySearchBox;
        String selectedCity;
        std::map<String, Vector<String>> queryToLabels;             // query -> list of display names
        std::map<String, std::pair<double, double>> labelToCoords;  // display_name -> (lat,lon)
        std::future<Network::HttpResponse> pendingSearch;
        String pendingQuery;
        double lastSearchDispatchTime = 0.0;
        Network::HttpClient httpClient{"https://nominatim.openstreetmap.org"};
        // Last picked info for HUD
        bool hasLastPicked = false;
        String lastPickedLabel;
        double lastPickedLat = 0.0;
        double lastPickedLon = 0.0;

        // Camera mode implementations
        void handleTurntableInput(ImGuiIO const& io, ImVec2 const& mouseDelta);
        void handleFlyInput(ImGuiIO const& io, ImVec2 const& mouseDelta);
        void handlePanInput(ImGuiIO const& io, ImVec2 const& mouseDelta);
        void handleTruckInput(ImGuiIO const& io, ImVec2 const& mouseDelta);

        // Camera calculations
        Vec3 getCurrentCameraPosition() const;
        Vec3 getCurrentCameraTarget() const;
        void syncCameraStates();  // Smooth transitions between modes
        void startFocusRotateTo(Vec3 const& markerOnSphere);
        void updateFocusRotateAnimation();

        // Quaternion and vector math helpers
        Quat quatMultiply(Quat const& a, Quat const& b) const;
        Quat quatFromAxisAngle(float x, float y, float z, float angle) const;
        void quatToMatrix(Quat const& q, float* matrix) const;
        Vec3 vec3Normalize(Vec3 const& v) const;
        Vec3 vec3Cross(Vec3 const& a, Vec3 const& b) const;
        float vec3Dot(Vec3 const& a, Vec3 const& b) const;
        float vec3Length(Vec3 const& v) const;

        // UI helpers
        void renderCameraToolbar();
        void renderCitySearch();

    public:
        EarthView();
        ~EarthView() override = default;

        bool initialize() override;
        void finalize() override;
        protected:
        void renderContent() override;

    private:
        // OpenGL setup and cleanup
        void ensureGL();
        void destroyGL();
        bool createShaders();
        bool createSkyboxShaders();
        bool createMarkerShaders();
        bool createMarker3DShaders();
        void setupBuffers();
        void setupSkyboxBuffers();
        void setupMarkerBuffers();
        void setupMarkerSphere();
        void ensureFramebuffer(int width, int height);

        // Geometry generation
        void generateSphere();

        // Texture loading
        bool loadTextures();
        GLuint loadTextureFromImage(String const& imagePath);

        // Rendering
        void renderSphere(ImVec2 const& canvasSize);
        void renderSkybox(float const* proj, float const* viewRotationOnly);
        void renderMarker(float const* proj, float const* view);
        void renderLocationHUD(ImVec2 const& origin, ImVec2 const& avail);

        // Matrix math helpers
        using Mat4 = Array<float, 16>;
        Mat4 createIdentityMatrix() const;
        Mat4 createPerspectiveMatrix(float fov, float aspect, float near, float far) const;
        Mat4 createLookAtMatrix(Vec3 const& eye, Vec3 const& target, Vec3 const& up) const;
        Mat4 multiplyMatrices(Mat4 const& a, Mat4 const& b) const;

        // Settings management
        void loadSettings();
    };
}
