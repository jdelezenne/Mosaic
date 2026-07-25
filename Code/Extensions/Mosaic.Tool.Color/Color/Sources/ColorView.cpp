#include "ColorView.hpp"

#include "Mosaic/Core/MathUtilities.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/UI/ColorConversion.hpp"
#include "Mosaic/UI/ImGui.hpp"
#include "Mosaic/UI/ImageUtilities.hpp"
#include "Mosaic/UI/ToolBarLayout.hpp"

#include "Mosaic/Core/Foundation.hpp"

namespace Mosaic
{
    ColorView::ColorView()
        : ToolView(UI::ViewLayoutFlags::ToolBar)
        , currentColor(1, 0, 0, 1)
        , hue(0.0f)
        , saturation(1.0f)
        , value(1.0f)
        , alpha(1.0f)
        , squareTextureWidth(256)
        , squareTextureHeight(256)
        , barTextureWidth(256)
        , barTextureHeight(16)
        , pickerMode(0)
        , uiColorSpace(1)
        , pickerShape(0)
        , hexText("#FF0000FF")
    {
        for (int i = 0; i < NumModes; ++i)
        {
            squareTextureId[i] = 0;
            barTextureId[i] = 0;
            squareDirty[i] = true;
            barDirty[i] = true;
        }
        circleTextureId = 0;
        circleDirty = true;
    }

    ColorView::~ColorView()
    {
        releaseTextures();
    }

    bool ColorView::initialize()
    {
        // Load initial settings
        Mosaic::Color const init = ExtensionSettings::get<Mosaic::Color>("initialColor");
        ImVec4 initV = UI::toImVec4(init);
        currentColor = initV;
        alpha = initV.w;
        pickerMode = 0;
        rgbToHsv(initV.x, initV.y, initV.z, hue, saturation, value);
        hexText = colorToHex(initV, true);
        return true;
    }

    void ColorView::finalize()
    {
        releaseTextures();
    }

    void ColorView::renderToolBar()
    {
        if (UI::Toolbar::begin("ColorToolBar"))
        {
            // Left side: mode combo
            ImGui::alignTextToFramePadding();
            ImGui::text("Mode:");
            ImGui::sameLine();
            ImGui::setNextItemWidth(120);
            char const* label = uiColorSpace == 0 ? "RGB" : "HSV";
            if (ImGui::beginCombo("##colorspace", label))
            {
                bool sel0 = uiColorSpace == 0;
                bool sel1 = uiColorSpace == 1;
                if (ImGui::selectable("RGB", sel0))
                    uiColorSpace = 0;
                if (ImGui::selectable("HSV", sel1))
                    uiColorSpace = 1;
                ImGui::endCombo();
            }

            ImGui::sameLine();
            ImGui::text("Shape:");
            ImGui::sameLine();
            ImGui::setNextItemWidth(120);
            char const* shapeLabel = pickerShape == 0 ? "Square" : "Circle";
            if (ImGui::beginCombo("##pickershape", shapeLabel))
            {
                bool selSq = pickerShape == 0;
                bool selCi = pickerShape == 1;
                if (ImGui::selectable("Square", selSq))
                    pickerShape = 0;
                if (ImGui::selectable("Circle", selCi))
                    pickerShape = 1;
                ImGui::endCombo();
            }

            // HSV layout combo (only when HSV is selected)
            if (uiColorSpace == 1)
            {
                ImGui::sameLine();
                ImGui::text("Layout:");
                ImGui::sameLine();
                ImGui::setNextItemWidth(160);
                char const* layoutLabel = (pickerMode == 0) ? "Square (SV + H)" : (pickerMode == 1) ? "Square (HS + V)"
                                                                                                    : "Square (HV + S)";
                if (ImGui::beginCombo("##hsvlayout", layoutLabel))
                {
                    bool s0 = pickerMode == 0, s1 = pickerMode == 1, s2 = pickerMode == 2;

                    if (ImGui::selectable("Square (SV + H)", s0))
                        pickerMode = 0;

                    if (ImGui::selectable("Square (HS + V)", s1))
                        pickerMode = 1;

                    if (ImGui::selectable("Square (HV + S)", s2))
                        pickerMode = 2;
                    ImGui::endCombo();
                }
            }

            // Right side: color swatch and hex field
            float const rightWidth = 180.0f + ImGui::GetFrameHeight() + ImGui::getStyle().ItemSpacing.x * 3.0f;
            UI::Toolbar::rowWithRightWidth(
                []()
                {
                },
                [](float)
                {
                },
                rightWidth,
                [this]()
                {
                    ImVec2 const swatchSize(ImGui::GetFrameHeight() * 1.6f, ImGui::GetFrameHeight());
                    ImVec2 const pos = ImGui::GetCursorScreenPos();
                    ImDrawList* dl = ImGui::GetWindowDrawList();
                    dl->AddRectFilled(pos, ImVec2(pos.x + swatchSize.x, pos.y + swatchSize.y), IM_COL32((int)(currentColor.x * 255), (int)(currentColor.y * 255), (int)(currentColor.z * 255), (int)(currentColor.w * 255)));
                    dl->AddRect(pos, ImVec2(pos.x + swatchSize.x, pos.y + swatchSize.y), IM_COL32(0, 0, 0, 255));
                    ImGui::invisibleButton("##swatch", swatchSize);
                    ImGui::sameLine();
                    ImGui::setNextItemWidth(160);

                    if (ImGui::inputText("##hex", hexText))
                    {
                        float r, g, b, a;
                        if (parseHexColor(hexText, r, g, b, a))
                        {
                            currentColor = ImVec4(r, g, b, a);
                            rgbToHsv(r, g, b, hue, saturation, value);
                            squareDirty[0] = squareDirty[1] = squareDirty[2] = true;
                            barDirty[0] = barDirty[1] = barDirty[2] = true;
                        }
                    }
                });

            UI::Toolbar::end();
        }
    }

    void ColorView::renderContent()
    {
        ImGui::beginGroup();
        ensureSquareTexture(pickerMode);
        ensureBarTexture(pickerMode);
        if (pickerShape == 1)
            ensureCircleTexture();

        // Layout similar to the reference: square on top, bar below
        ImVec2 const squareTopLeft = ImGui::GetCursorScreenPos();
        ImVec2 const squareSize(static_cast<float>(squareTextureWidth), static_cast<float>(squareTextureHeight));
        if (pickerShape == 0)
        {
            ImGui::Image(reinterpret_cast<void*>(static_cast<intptr_t>(squareTextureId[pickerMode])), squareSize);
        }
        else
        {
            ImGui::Image(reinterpret_cast<void*>(static_cast<intptr_t>(circleTextureId)), squareSize);
        }
        ImGui::dummy(ImVec2(0, 6));
        ImVec2 const barTopLeft = ImGui::GetCursorScreenPos();
        ImVec2 const barSize(static_cast<float>(barTextureWidth), static_cast<float>(barTextureHeight));
        ImGui::Image(reinterpret_cast<void*>(static_cast<intptr_t>(barTextureId[pickerMode])), barSize);

        handleInteractions(squareTopLeft, squareSize, barTopLeft, barSize);
        drawSelectionOverlays(squareTopLeft, squareSize, barTopLeft, barSize);

        ImGui::endGroup();

        ImGui::spacing();
        // Mode toggle for HSV square layout and numeric controls
        bool rgbEdited = false;
        if (uiColorSpace == 1)
        {
            // HSV square layout selection now in toolbar combo when HSV mode is active

            float beforeH = hue, beforeS = saturation, beforeV = value, beforeA = alpha;
            // H slider using hue bar texture
            ImGui::alignTextToFramePadding();
            ImGui::text("H");
            ImGui::sameLine();
            ensureBarTexture(0);
            float hTmp = hue;
            if (drawTextureSlider("##hsv_h", &hTmp, barTextureId[0]))
                hue = hTmp;
            // S slider gradient from gray to current hue
            {
                ImGui::alignTextToFramePadding();
                ImGui::text("S");
                ImGui::sameLine();
                float r0, g0, b0;
                hsvToRgb(hue, 0.0f, value, r0, g0, b0);
                float r1, g1, b1;
                hsvToRgb(hue, 1.0f, value, r1, g1, b1);
                ImU32 left = IM_COL32((int)(r0 * 255), (int)(g0 * 255), (int)(b0 * 255), 255);
                ImU32 right = IM_COL32((int)(r1 * 255), (int)(g1 * 255), (int)(b1 * 255), 255);
                drawGradientSlider("##hsv_s", &saturation, left, right);
            }
            // V slider gradient from black to current color at V=1
            {
                ImGui::alignTextToFramePadding();
                ImGui::text("V");
                ImGui::sameLine();
                float rr, gg, bb;
                hsvToRgb(hue, saturation, 1.0f, rr, gg, bb);
                ImU32 left = IM_COL32(0, 0, 0, 255);
                ImU32 right = IM_COL32((int)(rr * 255), (int)(gg * 255), (int)(bb * 255), 255);
                drawGradientSlider("##hsv_v", &value, left, right);
            }
            // A slider on checkerboard
            {
                ImGui::alignTextToFramePadding();
                ImGui::text("A");
                ImGui::sameLine();
                ImDrawList* dl = ImGui::GetWindowDrawList();
                ImVec2 pos = ImGui::GetCursorScreenPos();
                float width = 240.0f;
                float h = ImGui::GetFrameHeight();
                drawAlphaChecker(dl, pos, ImVec2(width, h));
                float cr, cg, cb;
                hsvToRgb(hue, saturation, value, cr, cg, cb);
                ImU32 left = IM_COL32((int)(cr * 255), (int)(cg * 255), (int)(cb * 255), 0);
                ImU32 right = IM_COL32((int)(cr * 255), (int)(cg * 255), (int)(cb * 255), 255);
                drawGradientSlider("##hsv_a", &alpha, left, right);
            }

            hue = std::clamp(hue, 0.0f, 1.0f);
            saturation = std::clamp(saturation, 0.0f, 1.0f);
            value = std::clamp(value, 0.0f, 1.0f);
            alpha = std::clamp(alpha, 0.0f, 1.0f);

            if (hue != beforeH)
                squareDirty[0] = true;
            if (value != beforeV)
                squareDirty[1] = true;
            if (saturation != beforeS)
                squareDirty[2] = true;
        }
        else
        {
            // RGB mode colored sliders
            float r, g, b; // derive from current HSV to reflect picker changes
            hsvToRgb(hue, saturation, value, r, g, b);
            float a = alpha;
            ImGui::alignTextToFramePadding();
            ImGui::text("R");
            ImGui::sameLine();
            bool rChanged = drawGradientSlider("##rgb_r", &r, IM_COL32(0, 0, 0, 255), IM_COL32(255, 0, 0, 255));
            ImGui::alignTextToFramePadding();
            ImGui::text("G");
            ImGui::sameLine();
            bool gChanged = drawGradientSlider("##rgb_g", &g, IM_COL32(0, 0, 0, 255), IM_COL32(0, 255, 0, 255));
            ImGui::alignTextToFramePadding();
            ImGui::text("B");
            ImGui::sameLine();
            bool bChanged = drawGradientSlider("##rgb_b", &b, IM_COL32(0, 0, 0, 255), IM_COL32(0, 0, 255, 255));
            ImGui::alignTextToFramePadding();
            ImGui::text("A");
            ImGui::sameLine();
            ImDrawList* dl = ImGui::GetWindowDrawList();
            ImVec2 pos = ImGui::GetCursorScreenPos();
            float width = 240.0f;
            float ht = ImGui::GetFrameHeight();
            drawAlphaChecker(dl, pos, ImVec2(width, ht));
            ImU32 leftA = IM_COL32((int)(r * 255), (int)(g * 255), (int)(b * 255), 0);
            ImU32 rightA = IM_COL32((int)(r * 255), (int)(g * 255), (int)(b * 255), 255);
            bool aChanged = drawGradientSlider("##rgb_a", &a, leftA, rightA);
            if (rChanged || gChanged || bChanged || aChanged)
            {
                r = std::clamp(r, 0.0f, 1.0f);
                g = std::clamp(g, 0.0f, 1.0f);
                b = std::clamp(b, 0.0f, 1.0f);
                a = std::clamp(a, 0.0f, 1.0f);
                currentColor = ImVec4(r, g, b, a);
                alpha = a;
                rgbToHsv(r, g, b, hue, saturation, value);
                squareDirty[0] = squareDirty[1] = squareDirty[2] = true;
                barDirty[0] = barDirty[1] = barDirty[2] = true;
                rgbEdited = true;
            }
        }

        // Update currentColor preview (not drawn yet)
        if (!rgbEdited)
        {
            float r, g, b;
            hsvToRgb(hue, saturation, value, r, g, b);
            currentColor = ImVec4(r, g, b, alpha);
        }
        hexText = colorToHex(currentColor, true);
    }

    void ColorView::drawSelectionOverlays(ImVec2 const& squareTopLeft, ImVec2 const& squareSize, ImVec2 const& barTopLeft, ImVec2 const& barSize)
    {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        // Square selection (small white circle with black outline)
        float sx = squareTopLeft.x;
        float sy = squareTopLeft.y;
        if (pickerShape == 0)
        {
            if (pickerMode == 0)
            {
                sx += saturation * squareSize.x;
                sy += (1.0f - value) * squareSize.y;
            }
            else if (pickerMode == 1)
            {
                sx += hue * squareSize.x;
                sy += saturation * squareSize.y;
            }
            else /*pickerMode==2*/
            {
                sx += hue * squareSize.x;
                sy += (1.0f - value) * squareSize.y;
            }
        }
        else
        {
            // Clamp marker to circle
            float cx = squareTopLeft.x + squareSize.x * 0.5f;
            float cy = squareTopLeft.y + squareSize.y * 0.5f;
            float radius = std::min(squareSize.x, squareSize.y) * 0.5f;
            float ang = hue * Mosaic::MathUtilities::Tau;
            float r = std::clamp(saturation, 0.0f, 1.0f) * radius;
            sx = cx + std::cos(ang) * r;
            sy = cy + std::sin(ang) * r;
        }
        ImVec2 pos(sx, sy);
        dl->AddCircle(pos, 6.0f, IM_COL32(0, 0, 0, 255), 0, 2.0f);
        dl->AddCircle(pos, 5.0f, IM_COL32(255, 255, 255, 255), 0, 2.0f);

        // Bar selection (vertical marker line)
        float bx = barTopLeft.x;
        if (pickerMode == 0)
            bx += hue * barSize.x;
        else if (pickerMode == 1)
            bx += value * barSize.x;
        else
            bx += saturation * barSize.x;
        ImVec2 top(bx, barTopLeft.y);
        ImVec2 bottom(bx, barTopLeft.y + barSize.y);
        dl->AddLine(top, bottom, IM_COL32(255, 255, 255, 255), 2.0f);
        dl->AddLine(ImVec2(bx + 1, top.y), ImVec2(bx + 1, bottom.y), IM_COL32(0, 0, 0, 255), 1.0f);
    }

    void ColorView::handleInteractions(ImVec2 const& squareTopLeft, ImVec2 const& squareSize, ImVec2 const& barTopLeft, ImVec2 const& barSize)
    {
        ImVec2 const mouse = ImGui::GetIO().MousePos;
        bool const mouseDown = ImGui::isMouseDown(ImGui::MouseButton::Left);

        ImRect squareRect(squareTopLeft, ImVec2(squareTopLeft.x + squareSize.x, squareTopLeft.y + squareSize.y));
        ImRect barRect(barTopLeft, ImVec2(barTopLeft.x + barSize.x, barTopLeft.y + barSize.y));

        if (mouseDown)
        {
            if (squareRect.Contains(mouse))
            {
                if (pickerShape == 0)
                {
                    float rx = std::clamp((mouse.x - squareTopLeft.x) / squareSize.x, 0.0f, 1.0f);
                    float ry = std::clamp((mouse.y - squareTopLeft.y) / squareSize.y, 0.0f, 1.0f);

                    if (pickerMode == 0)
                    {
                        saturation = rx;
                        value = 1.0f - ry;
                    }
                    else if (pickerMode == 1)
                    {
                        hue = rx;
                        saturation = ry;
                        barDirty[1] = false; // bar is V gradient independent of H,S
                    }
                    else
                    {
                        hue = rx;
                        value = 1.0f - ry;
                        barDirty[2] = false; // bar is S gradient
                    }
                }
                else
                {
                    // Circle interaction: set hue by angle, saturation by radius
                    float cx = squareTopLeft.x + squareSize.x * 0.5f;
                    float cy = squareTopLeft.y + squareSize.y * 0.5f;
                    float dx = mouse.x - cx;
                    float dy = mouse.y - cy;
                    float ang = std::atan2(dy, dx);

                    if (ang < 0.0f)
                        ang += Mosaic::MathUtilities::Tau;
                    hue = ang / Mosaic::MathUtilities::Tau;
                    float radius = std::min(squareSize.x, squareSize.y) * 0.5f;
                    float r = std::sqrt(dx * dx + dy * dy) / radius;
                    saturation = std::clamp(r, 0.0f, 1.0f);
                }
            }
            else if (barRect.Contains(mouse))
            {
                float t = std::clamp((mouse.x - barTopLeft.x) / barSize.x, 0.0f, 1.0f);
                if (pickerMode == 0)
                {
                    hue = t;
                    squareDirty[0] = true;
                }
                else if (pickerMode == 1)
                {
                    value = t;
                    squareDirty[1] = true;
                }
                else
                {
                    saturation = t;
                    squareDirty[2] = true;
                }
            }
        }
    }

    void ColorView::ensureSquareTexture(int mode)
    {
        if (squareTextureId[mode] != 0 && !squareDirty[mode])
            return;

        // Generate textures for each mode to match Blender variants
        Vector<uint8> pixels(static_cast<size_t>(squareTextureWidth) * static_cast<size_t>(squareTextureHeight) * 4u);
        for (int y = 0; y < squareTextureHeight; ++y)
        {
            float ry = static_cast<float>(y) / static_cast<float>(squareTextureHeight - 1);

            for (int x = 0; x < squareTextureWidth; ++x)
            {
                float rx = static_cast<float>(x) / static_cast<float>(squareTextureWidth - 1);
                float H = hue;
                float S = 1.0f;
                float V = 1.0f;
                if (mode == 0)
                {
                    S = rx;
                    V = 1.0f - ry;
                }
                else if (mode == 1)
                {
                    H = rx;
                    S = ry;
                    V = value;
                }
                else /*mode==2*/
                {
                    H = rx;
                    V = 1.0f - ry;
                    S = saturation;
                }
                float r, g, b;
                hsvToRgb(H, S, V, r, g, b);
                std::size_t idx = static_cast<std::size_t>(y) * static_cast<std::size_t>(squareTextureWidth) * 4u + static_cast<std::size_t>(x) * 4u;
                pixels[idx + 0] = static_cast<uint8>(r * 255.0f + 0.5f);
                pixels[idx + 1] = static_cast<uint8>(g * 255.0f + 0.5f);
                pixels[idx + 2] = static_cast<uint8>(b * 255.0f + 0.5f);
                pixels[idx + 3] = 255u;
            }
        }

        ImageUtilities::ImageData data;
        data.width = squareTextureWidth;
        data.height = squareTextureHeight;
        data.channels = 4;
        data.pixels = std::move(pixels);
        if (squareTextureId[mode] != 0)
        {
            GLuint id = squareTextureId[mode];
            glDeleteTextures(1, &id);
        }
        squareTextureId[mode] = ImageUtilities::createGLTexture(data);
        squareDirty[mode] = false;
    }

    void ColorView::ensureBarTexture(int mode)
    {
        if (barTextureId[mode] != 0 && !barDirty[mode])
            return;

        Vector<uint8> pixels(static_cast<size_t>(barTextureWidth) * static_cast<size_t>(barTextureHeight) * 4u);
        for (int x = 0; x < barTextureWidth; ++x)
        {
            float t = static_cast<float>(x) / static_cast<float>(barTextureWidth - 1);
            float H = hue, S = saturation, V = value;
            if (mode == 0)
            {
                H = t;
                S = 1.0f;
                V = 1.0f;
            }
            else if (mode == 1)
            {
                V = t;
            }
            else /*mode==2*/
            {
                S = t;
            }
            float r, g, b;
            hsvToRgb(H, S, V, r, g, b);

            for (int y = 0; y < barTextureHeight; ++y)
            {
                std::size_t idx = static_cast<std::size_t>(y) * static_cast<std::size_t>(barTextureWidth) * 4u + static_cast<std::size_t>(x) * 4u;
                pixels[idx + 0] = static_cast<uint8>(r * 255.0f + 0.5f);
                pixels[idx + 1] = static_cast<uint8>(g * 255.0f + 0.5f);
                pixels[idx + 2] = static_cast<uint8>(b * 255.0f + 0.5f);
                pixels[idx + 3] = 255u;
            }
        }

        ImageUtilities::ImageData data;
        data.width = barTextureWidth;
        data.height = barTextureHeight;
        data.channels = 4;
        data.pixels = std::move(pixels);
        if (barTextureId[mode] != 0)
        {
            GLuint id = barTextureId[mode];
            glDeleteTextures(1, &id);
        }
        barTextureId[mode] = ImageUtilities::createGLTexture(data);
        barDirty[mode] = false;
    }

    void ColorView::releaseTextures()
    {
        for (int i = 0; i < NumModes; ++i)
        {
            if (squareTextureId[i] != 0)
            {
                GLuint id = squareTextureId[i];
                glDeleteTextures(1, &id);
                squareTextureId[i] = 0;
            }

            if (barTextureId[i] != 0)
            {
                GLuint id2 = barTextureId[i];
                glDeleteTextures(1, &id2);
                barTextureId[i] = 0;
            }
        }
    }

    ImU32 ColorView::packRGBA(float r, float g, float b, float a)
    {
        return IM_COL32(
            static_cast<int>(r * 255.0f + 0.5f),
            static_cast<int>(g * 255.0f + 0.5f),
            static_cast<int>(b * 255.0f + 0.5f),
            static_cast<int>(a * 255.0f + 0.5f));
    }

    void ColorView::hsvToRgb(float h, float s, float v, float& r, float& g, float& b)
    {
        if (s <= 0.0f)
        {
            r = g = b = v;
            return;
        }
        h = std::fmodf(h, 1.0f);
        if (h < 0.0f)
            h += 1.0f;
        float hf = h * 6.0f;
        int i = static_cast<int>(std::floor(hf));
        float f = hf - static_cast<float>(i);
        float p = v * (1.0f - s);
        float q = v * (1.0f - s * f);
        float t = v * (1.0f - s * (1.0f - f));
        switch (i % 6)
        {
            case 0:
                r = v;
                g = t;
                b = p;
                break;
            case 1:
                r = q;
                g = v;
                b = p;
                break;
            case 2:
                r = p;
                g = v;
                b = t;
                break;
            case 3:
                r = p;
                g = q;
                b = v;
                break;
            case 4:
                r = t;
                g = p;
                b = v;
                break;
            case 5:
                r = v;
                g = p;
                b = q;
                break;
        }
    }

    void ColorView::rgbToHsv(float r, float g, float b, float& h, float& s, float& v)
    {
        float maxc = std::max(r, std::max(g, b));
        float minc = std::min(r, std::min(g, b));
        v = maxc;
        float d = maxc - minc;
        s = (maxc == 0.0f) ? 0.0f : d / maxc;
        if (d == 0.0f)
        {
            h = 0.0f;
            return;
        }

        if (maxc == r)
            h = (g - b) / d + (g < b ? 6.0f : 0.0f);
        else if (maxc == g)
            h = (b - r) / d + 2.0f;
        else
            h = (r - g) / d + 4.0f;
        h /= 6.0f;
    }

    bool ColorView::parseHexColor(String const& text, float& r, float& g, float& b, float& a)
    {
        String s = text;
        if (!s.isEmpty() && s[0] == '#')
            s.removeRange(0, 1);
        if (!(s.getCount() == 6 || s.getCount() == 8))
            return false;
        a = 1.0f;
        unsigned int rv = 0, gv = 0, bv = 0, av = 255;
        auto prv = StringUtilities::tryParseUInt32(s.substring(0, 2), 16);
        auto pgv = StringUtilities::tryParseUInt32(s.substring(2, 2), 16);
        auto pbv = StringUtilities::tryParseUInt32(s.substring(4, 2), 16);
        if (!prv.hasValue() || !pgv.hasValue() || !pbv.hasValue())
            return false;
        rv = prv.getValue();
        gv = pgv.getValue();
        bv = pbv.getValue();
        if (s.getCount() == 8)
        {
            auto pav = StringUtilities::tryParseUInt32(s.substring(6, 2), 16);
            if (!pav.hasValue())
                return false;
            av = pav.getValue();
        }
        r = rv / 255.0f;
        g = gv / 255.0f;
        b = bv / 255.0f;
        a = av / 255.0f;
        return true;
    }

    String ColorView::colorToHex(ImVec4 const& c, bool includeAlpha)
    {
        char buf[10];
        int r = std::clamp((int)std::round(c.x * 255.0f), 0, 255);
        int g = std::clamp((int)std::round(c.y * 255.0f), 0, 255);
        int b = std::clamp((int)std::round(c.z * 255.0f), 0, 255);
        int a = std::clamp((int)std::round(c.w * 255.0f), 0, 255);
        if (includeAlpha)
            std::snprintf(buf, sizeof(buf), "#%02X%02X%02X%02X", r, g, b, a);
        else
            std::snprintf(buf, sizeof(buf), "#%02X%02X%02X", r, g, b);
        return String(buf);
    }
}

void Mosaic::ColorView::ensureCircleTexture()
{
    if (circleTextureId != 0 && !circleDirty)
        return;

    // Generate an HSV color wheel texture (simple polar mapping)
    int w = squareTextureWidth;
    int h = squareTextureHeight;
    Vector<uint8> pixels(static_cast<size_t>(w) * static_cast<size_t>(h) * 4u);
    float cx = (w - 1) * 0.5f;
    float cy = (h - 1) * 0.5f;
    float radius = std::min(cx, cy);
    for (int y = 0; y < h; ++y)
    {
        for (int x = 0; x < w; ++x)
        {
            float dx = (float)x - cx;
            float dy = (float)y - cy;
            float r = std::sqrt(dx * dx + dy * dy) / radius;
            float ang = std::atan2(dy, dx); // -pi..pi
            float H = (ang / Mosaic::MathUtilities::Tau);
            if (H < 0.0f)
                H += 1.0f;
            float S = std::clamp(r, 0.0f, 1.0f);
            float V = 1.0f;
            float rr, gg, bb;
            hsvToRgb(H, S, V, rr, gg, bb);
            size_t idx = (size_t(y) * size_t(w) + size_t(x)) * 4u;
            if (r <= 1.0f)
            {
                pixels[idx + 0] = (uint8)(rr * 255.0f + 0.5f);
                pixels[idx + 1] = (uint8)(gg * 255.0f + 0.5f);
                pixels[idx + 2] = (uint8)(bb * 255.0f + 0.5f);
                pixels[idx + 3] = 255u;
            }
            else
            {
                pixels[idx + 0] = 0;
                pixels[idx + 1] = 0;
                pixels[idx + 2] = 0;
                pixels[idx + 3] = 0;
            }
        }
    }

    ImageUtilities::ImageData data;
    data.width = w;
    data.height = h;
    data.channels = 4;
    data.pixels = std::move(pixels);
    if (circleTextureId != 0)
    {
        GLuint id = circleTextureId;
        glDeleteTextures(1, &id);
    }
    circleTextureId = ImageUtilities::createGLTexture(data);
    circleDirty = false;
}

void Mosaic::ColorView::drawAlphaChecker(ImDrawList* dl, ImVec2 const& pos, ImVec2 const& size, int cells)
{
    float const cell = std::max(2.0f, size.y / static_cast<float>(cells));
    int cols = static_cast<int>(std::ceil(size.x / cell));
    int rows = static_cast<int>(std::ceil(size.y / cell));
    for (int y = 0; y < rows; ++y)
    {
        for (int x = 0; x < cols; ++x)
        {
            bool alt = ((x + y) % 2) == 0;
            ImU32 col = alt ? IM_COL32(200, 200, 200, 255) : IM_COL32(150, 150, 150, 255);
            ImVec2 a = ImVec2(pos.x + x * cell, pos.y + y * cell);
            ImVec2 b = ImVec2(std::min(a.x + cell, pos.x + size.x), std::min(a.y + cell, pos.y + size.y));
            dl->AddRectFilled(a, b, col);
        }
    }
}

bool Mosaic::ColorView::drawGradientSlider(char const* label, float* value, ImU32 left, ImU32 right, float width)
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
        *value = std::clamp(t, 0.0f, 1.0f);
        changed = true;
    }
    if (ImGui::isItemActive() && ImGui::isMouseDown(ImGui::MouseButton::Left))
    {
        float t = (ImGui::GetIO().MousePos.x - pos.x) / width;
        float newVal = std::clamp(t, 0.0f, 1.0f);
        if (newVal != *value)
        {
            *value = newVal;
            changed = true;
        }
    }
    float mx = pos.x + (*value) * width;
    dl->AddLine(ImVec2(mx, pos.y), ImVec2(mx, pos.y + h), IM_COL32(255, 255, 255, 255), 2.0f);
    dl->AddLine(ImVec2(mx + 1, pos.y), ImVec2(mx + 1, pos.y + h), IM_COL32(0, 0, 0, 255), 1.0f);
    return changed;
}

bool Mosaic::ColorView::drawTextureSlider(char const* label, float* value, uint32 textureId, float width)
{
    float h = ImGui::GetFrameHeight();
    ImVec2 pos = ImGui::GetCursorScreenPos();
    ImGui::SetNextItemAllowOverlap();
    ImGui::Image(reinterpret_cast<void*>(static_cast<intptr_t>(textureId)), ImVec2(width, h));
    ImGui::setCursorScreenPos(pos);
    ImGui::invisibleButton(label, ImVec2(width, h));
    bool changed = false;
    if (ImGui::isItemHovered() && ImGui::isMouseClicked(ImGui::MouseButton::Left))
    {
        float t = (ImGui::GetIO().MousePos.x - pos.x) / width;
        *value = std::clamp(t, 0.0f, 1.0f);
        changed = true;
    }
    if (ImGui::isItemActive() && ImGui::isMouseDown(ImGui::MouseButton::Left))
    {
        float t = (ImGui::GetIO().MousePos.x - pos.x) / width;
        float newVal = std::clamp(t, 0.0f, 1.0f);
        if (newVal != *value)
        {
            *value = newVal;
            changed = true;
        }
    }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float mx = pos.x + (*value) * width;
    dl->AddLine(ImVec2(mx, pos.y), ImVec2(mx, pos.y + h), IM_COL32(255, 255, 255, 255), 2.0f);
    dl->AddLine(ImVec2(mx + 1, pos.y), ImVec2(mx + 1, pos.y + h), IM_COL32(0, 0, 0, 255), 1.0f);
    return changed;
}
