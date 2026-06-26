#pragma once

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Data/DataService.hpp"
#include "Mosaic/UI/DocumentView.hpp"
#include "Mosaic/UI/DropdownButton.hpp"
#include "Mosaic/UI/ViewOptionsButton.hpp"

#include <array>
#include <cmath>

namespace Mosaic
{
    class SystemService;

    class ImageView final : public UI::DocumentView
    {
    private:
        // Loaded data
        Data::Image image;
        Data::ImageBuffer imageBuffer;

        bool loaded = false;
        bool animated = false;

        // UI
        UI::DropdownButton optionsDropdown;
        UI::DropdownButton framesOptionsDropdown;
        UI::DropdownButton onionDropdown;
        UI::ViewOptionsButton viewOptionsButton;

        // Rendering state
        unsigned int glTextureId = 0;     // base image texture
        unsigned int maskedTextureId = 0; // texture after channel mask
        unsigned int shaderProgram = 0;
        unsigned int fbo = 0;
        int textureWidth = 0;
        int textureHeight = 0;

        // Channel toggles
        bool showR = true;
        bool showG = true;
        bool showB = true;
        bool showA = true;

        enum class BackgroundMode
        {
            Transparent,
            Filled,
            Checkered,
            Slashed,
        };
        BackgroundMode backgroundMode = BackgroundMode::Transparent;

        int checkerSize = 8;

        enum class SlashDirection
        {
            Forward,
            Backward,
        };
        SlashDirection slashDirection = SlashDirection::Forward;
        int slashThickness = 12;

        bool showGrid = false;
        int gridStep = 1;
        ImU32 gridColor = IM_COL32(0, 0, 0, 48);
        float gridThickness = 1.0f;

        // Checkerboard colors
        ImU32 checkerColor1 = IM_COL32(200, 200, 200, 255);
        ImU32 checkerColor2 = IM_COL32(150, 150, 150, 255);
        ImU32 bgFillColor = IM_COL32(235, 235, 235, 255);

        // Mouse info for status bar
        bool mouseOverImage = false;
        int mousePixelX = -1;
        int mousePixelY = -1;

        // Zoom state
        float zoomPercent = 100.0f; // manual zoom percent
        int presetIndex = 3;        // 0:12.5,1:25,2:50,3:100,4:200,5:400
        float fillZoomPercentCap = 100.0f;
        enum class PendingZoomAction
        {
            None,
            Fit,
            Fill
        };
        PendingZoomAction pendingZoomAction = PendingZoomAction::None;
        bool isSized = false;
        bool keepFramed = false;

        enum class DefaultZoomMode
        {
            OneHundred,
            Fit,
            Fill
        };
        DefaultZoomMode defaultZoomMode = DefaultZoomMode::Fit;
        bool defaultZoomApplied = false;
        int defaultZoomDelayFrames = 0;

        bool resetViewRequested = false;

        ImVec2 manualPanOffset = ImVec2(0.0f, 0.0f);

        // Rebuild flag
        bool displayNeedsUpdate = true;
        bool histogramNeedsUpdate = true;

        // Navigator
        bool showNavigator = true;
        enum class NavigatorPosition
        {
            Top,
            Bottom,
        };
        NavigatorPosition navigatorPosition = NavigatorPosition::Top;

        // Histogram
        enum class HistogramMode
        {
            Luminance,
            RGB,
            RGBAndLuminance,
            Red,
            Green,
            Blue,
        };

        enum class HistogramBackground
        {
            Dark,
            Light,
            Transparent,
        };

        HistogramMode histogramMode = HistogramMode::RGB;
        HistogramBackground histogramBackground = HistogramBackground::Transparent;
        Array<float, 256> lumaHistogram{};
        Array<float, 256> rHistogram{};
        Array<float, 256> gHistogram{};
        Array<float, 256> bHistogram{};

        // Pixel Inspector
        bool inspectorPickMode = false;
        int inspectorX = -1;
        int inspectorY = -1;
        int inspectorRadius = 5;
        bool inspectorJustActivated = false;

        // Animated playback
        bool playing = true;
        bool loop = true;
        bool hasFrameTiming = false;
        bool hasFrames = false;
        float speed = 1.0f;
        size_t currentFrame = 0;
        float frameTimer = 0.0f;

        // Onion skin settings (animated only)
        bool onionEnabled = false;
        enum class OnionMode
        {
            Merge,
            Tint
        };
        enum class OnionLayer
        {
            Back,
            Front
        };
        OnionMode onionMode = OnionMode::Merge;
        OnionLayer onionLayer = OnionLayer::Back;
        int onionOpacity = 30;
        ImVec4 onionPrevColor = ImVec4(1.0f, 0.0f, 0.0f, 1.0f);
        ImVec4 onionNextColor = ImVec4(0.0f, 0.0f, 1.0f, 1.0f);

        Vector<unsigned int> animatedFrameTextures;
        Vector<unsigned int> maskedAnimatedFrameTextures;
        bool frameMasksDirty = true;

        // Frames interactions
        bool framesDragSelecting = false;
        bool scrollToCurrentFrameRequested = false;

        enum class FramesLabelMode
        {
            Index,
            Time,
            Resolution,
        };
        FramesLabelMode framesLabelMode = FramesLabelMode::Index;

        enum class FramesLabelPosition
        {
            None,
            Bottom,
            Top
        };
        FramesLabelPosition framesLabelPosition = FramesLabelPosition::Bottom;

        // Frames toolbar input state
        String frameIndexInput;
        bool frameIndexEditing = false;
        int framesThumbSize = 96;

    public:
        ImageView();
        ~ImageView() override;

        bool initialize() override;
        void finalize() override;

        bool load() override;
        void onKeyPressed(int key, int mods) override;

        void registerViewSettings(UI::ViewSettings& settings) override;
        void saveViewState(UI::ViewSettings const& settings) const override;
        void loadViewState(UI::ViewSettings const& settings) override;

    protected:
        void renderToolBar() override;
        void renderStatusBar() override;
        void renderContent() override;

    private:
        void renderImageCanvas();

    private:
        void renderMainPanel();
        void renderHistogramPanel();
        void renderPixelInspectorPanel();
        void renderFramesPanel();
        void renderOptionsMenu();

        void setFrame(size_t index);
        void goToFirstFrame();
        void goToLastFrame();
        void goToPreviousFrame();
        void goToNextFrame();
        void playPauseAnimation();
        void stopAnimation();
        void frameContent();
        void zoomIn();
        void zoomOut();
        void zoomTo100();
        void zoomToFill();

        // Texture helpers
        void ensureTexture();
        void destroyTexture();
        void uploadTexture(Vector<uint8> const& pixels, int width, int height, Data::PixelFormat format);
        bool loadFrameTexture(size_t frameIndex);
        Vector<uint8> getFramePixels(size_t frameIndex, Data::PixelFormat& outFormat) const;
        void handleMouseZoom();

        // Shader-based masking
        void ensureMaskResources();
        void destroyMaskResources();
        bool createMaskShader();
        void renderMaskPass();
        unsigned int renderMaskToTexture(unsigned int sourceTextureId, int width, int height);

        // Filtering
        enum class FilterMode
        {
            Nearest,
            Linear
        };
        FilterMode filterMode = FilterMode::Nearest;
        void applyFilterParams(unsigned int textureId) const;

        void computeHistograms();
        Array<uint8, 4> samplePixelRGBAAt(int x, int y) const;

        // Inspector UI helpers
        static void drawAlphaChecker(ImDrawList* dl, ImVec2 const& pos, ImVec2 const& size, int cells = 6)
        {
            float cell = size.y / std::max(1, cells);
            int cols = std::max(1, (int)std::ceil(size.x / std::max(1.0f, cell)));
            ImU32 c1 = IM_COL32(200, 200, 200, 255);
            ImU32 c2 = IM_COL32(150, 150, 150, 255);

            for (int y = 0; y < cells; ++y)
            {
                for (int x = 0; x < cols; ++x)
                {
                    bool alt = ((x + y) % 2) == 0;
                    ImVec2 a(pos.x + x * cell, pos.y + y * cell);
                    ImVec2 b(pos.x + std::min(size.x, (x + 1) * cell), pos.y + std::min(size.y, (y + 1) * cell));
                    dl->AddRectFilled(a, b, alt ? c1 : c2);
                }
            }
        }

        static void drawGradientBarReadOnly(char const* label, float value01, ImU32 left, ImU32 right, float width = 240.0f)
        {
            float h = ImGui::GetFrameHeight();
            ImVec2 pos = ImGui::GetCursorScreenPos();
            ImDrawList* dl = ImGui::GetWindowDrawList();

            for (int x = 0; x < (int)width; ++x)
            {
                float t = (float)x / std::max(1, (int)width - 1);
                int lr = (left >> IM_COL32_R_SHIFT) & 0xFF;
                int lg = (left >> IM_COL32_G_SHIFT) & 0xFF;
                int lb = (left >> IM_COL32_B_SHIFT) & 0xFF;
                int la = (left >> IM_COL32_A_SHIFT) & 0xFF;
                int rr = (right >> IM_COL32_R_SHIFT) & 0xFF;
                int rg = (right >> IM_COL32_G_SHIFT) & 0xFF;
                int rb = (right >> IM_COL32_B_SHIFT) & 0xFF;
                int ra = (right >> IM_COL32_A_SHIFT) & 0xFF;
                int cr = (int)(lr + (rr - lr) * t + 0.5f);
                int cg = (int)(lg + (rg - lg) * t + 0.5f);
                int cb = (int)(lb + (rb - lb) * t + 0.5f);
                int ca = (int)(la + (ra - la) * t + 0.5f);
                ImU32 col = IM_COL32(cr, cg, cb, ca);
                dl->AddRectFilled(ImVec2(pos.x + x, pos.y), ImVec2(pos.x + x + 1.0f, pos.y + h), col);
            }
            ImGui::dummy(ImVec2(width, h));
            float mx = pos.x + (value01)*width;
            dl->AddLine(ImVec2(mx, pos.y), ImVec2(mx, pos.y + h), IM_COL32(255, 255, 255, 255), 2.0f);
            dl->AddLine(ImVec2(mx + 1, pos.y), ImVec2(mx + 1, pos.y + h), IM_COL32(0, 0, 0, 255), 1.0f);
        }

        static bool drawGradientSlider(char const* label, float* value01, ImU32 left, ImU32 right, float width = 240.0f)
        {
            float h = ImGui::GetFrameHeight();
            ImVec2 pos = ImGui::GetCursorScreenPos();
            ImDrawList* dl = ImGui::GetWindowDrawList();

            for (int x = 0; x < (int)width; ++x)
            {
                float t = (float)x / std::max(1, (int)width - 1);
                int lr = (left >> IM_COL32_R_SHIFT) & 0xFF;
                int lg = (left >> IM_COL32_G_SHIFT) & 0xFF;
                int lb = (left >> IM_COL32_B_SHIFT) & 0xFF;
                int la = (left >> IM_COL32_A_SHIFT) & 0xFF;
                int rr = (right >> IM_COL32_R_SHIFT) & 0xFF;
                int rg = (right >> IM_COL32_G_SHIFT) & 0xFF;
                int rb = (right >> IM_COL32_B_SHIFT) & 0xFF;
                int ra = (right >> IM_COL32_A_SHIFT) & 0xFF;
                int cr = (int)(lr + (rr - lr) * t + 0.5f);
                int cg = (int)(lg + (rg - lg) * t + 0.5f);
                int cb = (int)(lb + (rb - lb) * t + 0.5f);
                int ca = (int)(la + (ra - la) * t + 0.5f);
                ImU32 col = IM_COL32(cr, cg, cb, ca);
                dl->AddRectFilled(ImVec2(pos.x + x, pos.y), ImVec2(pos.x + x + 1.0f, pos.y + h), col);
            }
            ImGui::invisibleButton(label, ImVec2(width, h));
            bool changed = false;
            if (ImGui::isItemHovered() && ImGui::isMouseClicked(ImGui::MouseButton::Left))
            {
                float t = (ImGui::GetIO().MousePos.x - pos.x) / width;
                *value01 = std::clamp(t, 0.0f, 1.0f);
                changed = true;
            }

            if (ImGui::isItemActive() && ImGui::isMouseDown(ImGui::MouseButton::Left))
            {
                float t = (ImGui::GetIO().MousePos.x - pos.x) / width;
                float newVal = std::clamp(t, 0.0f, 1.0f);
                if (newVal != *value01)
                {
                    *value01 = newVal;
                    changed = true;
                }
            }
            float mx = pos.x + (*value01) * width;
            dl->AddLine(ImVec2(mx, pos.y), ImVec2(mx, pos.y + h), IM_COL32(255, 255, 255, 255), 2.0f);
            dl->AddLine(ImVec2(mx + 1, pos.y), ImVec2(mx + 1, pos.y + h), IM_COL32(0, 0, 0, 255), 1.0f);
            return changed;
        }

        // Animated image helpers
        void ensureAnimatedFrameTextures();
        void destroyAnimatedFrameTextures();
        void updateMaskedAnimatedFrameTextures();
        void advanceAnimation(float deltaSeconds);

        // Generic helpers for multi-frame content
        size_t getFrameCount() const;
        Data::ImageBuffer getFrameImage(size_t index) const;

        // Background helpers
        static void drawSlashedBackground(ImDrawList* dl, ImVec2 const& min, ImVec2 const& max, ImU32 backColor, ImU32 slashColor, float thickness, SlashDirection direction)
        {
            dl->AddRectFilled(min, max, backColor);
            float width = max.x - min.x;
            float height = max.y - min.y;
            float diag = std::sqrt(width * width + height * height);
            float lineThick = std::max(1.0f, thickness);
            float spacing = lineThick * 2.0f * 1.41421356f; // ensure equal stripe/gap along perpendicular at 45°
            for (float o = -diag; o < diag * 2.0f; o += spacing)
            {
                ImVec2 a;
                ImVec2 b;
                if (direction == SlashDirection::Forward)
                {
                    // Forward: '/' rising to the right
                    a = ImVec2(min.x + o - diag, max.y + diag);
                    b = ImVec2(min.x + o + height + diag, min.y - diag);
                }
                else
                {
                    // Backward: '\\' falling to the right
                    a = ImVec2(min.x + o - diag, min.y - diag);
                    b = ImVec2(min.x + o + height + diag, max.y + diag);
                }
                dl->AddLine(a, b, slashColor, lineThick);
            }
        }
    };
}
