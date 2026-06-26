#pragma once

#include "Mosaic/Core/Types.hpp"
#include "Mosaic/UI/Common.hpp"
#include "Mosaic/UI/ToolView.hpp"

namespace Mosaic
{
    class ColorView final : public UI::ToolView
    {
    private:
        ImVec4 currentColor;
        float hue;
        float saturation;
        float value;
        float alpha;

        static constexpr int NumModes = 3;  // 0: SV+H, 1: HS+V, 2: HV+S
        uint32 squareTextureId[NumModes];
        uint32 barTextureId[NumModes];
        uint32 circleTextureId;
        bool squareDirty[NumModes];
        bool barDirty[NumModes];
        bool circleDirty;
        int squareTextureWidth;
        int squareTextureHeight;
        int barTextureWidth;
        int barTextureHeight;

        int pickerMode;  // 0: SV+H, 1: HS+V, 2: HV+S

        // UI
        int uiColorSpace;  // 0: RGB, 1: HSV
        int pickerShape;   // 0: Square, 1: Circle
        String hexText;

    public:
        ColorView();
        ~ColorView() override;

        bool initialize() override;
        void finalize() override;

    protected:
        void renderToolBar() override;
        void renderContent() override;

    private:
        void drawSelectionOverlays(ImVec2 const& squareTopLeft, ImVec2 const& squareSize, ImVec2 const& barTopLeft, ImVec2 const& barSize);
        void handleInteractions(ImVec2 const& squareTopLeft, ImVec2 const& squareSize, ImVec2 const& barTopLeft, ImVec2 const& barSize);

        void ensureSquareTexture(int mode);
        void ensureBarTexture(int mode);
        void ensureCircleTexture();
        void releaseTextures();

        static ImU32 packRGBA(float r, float g, float b, float a);
        static void hsvToRgb(float h, float s, float v, float& r, float& g, float& b);
        static void rgbToHsv(float r, float g, float b, float& h, float& s, float& v);
        static bool parseHexColor(String const& text, float& r, float& g, float& b, float& a);
        static String colorToHex(ImVec4 const& c, bool includeAlpha = true);

        // UI helpers (colored sliders)
        static void drawAlphaChecker(ImDrawList* dl, ImVec2 const& pos, ImVec2 const& size, int cells = 6);
        static bool drawGradientSlider(char const* label, float* value, ImU32 left, ImU32 right, float width = 240.0f);
        bool drawTextureSlider(char const* label, float* value, uint32 textureId, float width = 240.0f);
    };
}
