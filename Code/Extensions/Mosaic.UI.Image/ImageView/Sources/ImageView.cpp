#include "ImageView.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Data/ImageDecoder.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/Graphics/GraphicsUtilities.hpp"
#include "Mosaic/Graphics/ImageConversions.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/Services/ViewSettingsService.hpp"
#include "Mosaic/UI/Common.hpp"
#include "Mosaic/UI/ThemeManager.hpp"
#include "Mosaic/UI/ToolBarLayout.hpp"
#include "Mosaic/UI/Utilities.hpp"
#include "Mosaic/UI/ViewOptionsButton.hpp"

#include <algorithm>

namespace Mosaic
{
    ImageView::ImageView()
        : DocumentView(UI::ViewLayoutFlags::ToolBar | UI::ViewLayoutFlags::StatusBar)
    {
    }

    ImageView::~ImageView()
    {
        finalize();
    }

    bool ImageView::initialize()
    {
        registerLocalPanel(UI::LocalPanelDefinition{
            .id = "canvas",
            .title = "Image",
            .icon = "🖼",
            .preferredDock = UI::DockPosition::Center,
            .togglable = false,
            .visibleByDefault = true,
            .renderer = [this]()
            {
                renderImageCanvas();
            },
        });

        registerLocalPanel(UI::LocalPanelDefinition{
            .id = "histogram",
            .title = "Histogram",
            .icon = "📈",
            .preferredDock = UI::DockPosition::Right,
            .togglable = true,
            .visibleByDefault = false,
            .renderer = [this]()
            {
                renderHistogramPanel();
            },
        });

        registerLocalPanel(UI::LocalPanelDefinition{
            .id = "inspector",
            .title = "Pixel Inspector",
            .icon = "🔍",
            .preferredDock = UI::DockPosition::Right,
            .togglable = true,
            .visibleByDefault = false,
            .renderer = [this]()
            {
                renderPixelInspectorPanel();
            },
        });

        registerLocalPanel(UI::LocalPanelDefinition{
            .id = "frames",
            .title = "Frames",
            .icon = "🎞",
            .preferredDock = UI::DockPosition::Bottom,
            .togglable = true,
            .visibleByDefault = true,
            .renderer = [this]()
            {
                renderFramesPanel();
            },
        });

        SettingsService* settingsService = MOSAIC_SERVICE(ViewSettingsService)->getStore();
        if (settingsService)
        {
            UI::ViewSettings vs(settingsService, String("ui/views/") + getId() + "/");
            registerViewSettings(vs);
            loadViewState(vs);
        }
        return true;
    }

    bool ImageView::load()
    {
        auto& dataService = getService<Data::DataService>();

        auto decoderOption = dataService.getResourceDecoder(getResourceId());
        if (!decoderOption.hasValue())
        {
            return false;
        }

        Data::Decoder* decoder = decoderOption.getValue();
        if (decoder == nullptr)
        {
            return false;
        }

        void const* data = decoder->getData();
        if (data == nullptr)
        {
            return false;
        }

        TypeId const typeId = decoder->getTypeId();
        if (typeId != MOSAIC_TYPE_ID(Data::Image))
        {
            return false;
        }

        imageBuffer = {};
        image = *static_cast<Data::Image const*>(data);
        loaded = image.isValid();
        animated = loaded && image.isAnimated();
        hasFrames = loaded && image.frames.getCount() != 0;
        hasFrameTiming = false;

        if (animated)
        {
            for (auto const& frame : image.frames)
            {
                if (frame.durationMs.hasValue())
                {
                    hasFrameTiming = true;
                    break;
                }
            }
        }

        currentFrame = 0;
        frameTimer = 0.0f;
        loop = (image.loopCount.getValueOr(0) == 0);

        if (loaded && !image.frames.isEmpty())
        {
            imageBuffer = image.frames[0].image;
            textureWidth = imageBuffer.width;
            textureHeight = imageBuffer.height;
            currentFrame = 0;
            displayNeedsUpdate = true;
            histogramNeedsUpdate = true;

            if (animated)
            {
                bool autoPlay = false;
                autoPlay = ExtensionSettings::get<bool>("autoPlayAnimated");
                playing = autoPlay;
            }

            bool hasMultipleFrames = image.frames.getCount() > 1;
            setLocalPanelTogglable("frames", hasMultipleFrames);
            if (!hasMultipleFrames)
            {
                setLocalPanelVisible("frames", false);
            }
        }

        displayNeedsUpdate = true;
        defaultZoomApplied = false;
        isSized = false;
        pendingZoomAction = PendingZoomAction::None;
        defaultZoomDelayFrames = 2;
        return loaded;
    }

    void ImageView::finalize()
    {
        SettingsService* settingsService = MOSAIC_SERVICE(ViewSettingsService)->getStore();
        if (settingsService)
        {
            UI::ViewSettings vs(settingsService, String("ui/views/") + getId() + "/");
            saveViewState(vs);
        }

        destroyMaskResources();
        destroyTexture();
        loaded = false;
    }

    void ImageView::renderContent()
    {
        renderLocalDockspaceAndPanels();
    }

    void ImageView::renderImageCanvas()
    {
        if (!loaded)
        {
            return;
        }

        if (animated)
        {
            auto viewService = tryGetService<UI::ViewService>();
            float dt = viewService ? viewService->getDeltaTime() : ImGui::GetIO().DeltaTime;
            advanceAnimation(dt);
        }

        if (!defaultZoomApplied)
        {
            String const zoomPref = ExtensionSettings::get<String>("defaultZoom");

            if (zoomPref == "100%")
            {
                zoomPercent = 100.0f;
                presetIndex = 3;
                resetViewRequested = true;
            }
            else if (zoomPref == "Fit")
            {
                pendingZoomAction = PendingZoomAction::Fit;
            }
            else if (zoomPref == "Fill")
            {
                pendingZoomAction = PendingZoomAction::Fill;
            }

            defaultZoomApplied = true;
        }

        if (keepFramed)
        {
            pendingZoomAction = PendingZoomAction::Fit;
        }

        renderMainPanel();
    }

    void ImageView::renderToolBar()
    {
        if (UI::Toolbar::begin("ImageToolBar"))
        {
            ImGuiStyle const& style = ImGui::getStyle();

            // Left side: channels, filter, zoom
            {
                ImGui::alignTextToFramePadding();
                ImGui::text("Channels:");
                ImGui::sameLine();
                bool channelsChanged = false;
                ImVec2 const smallBtn(ImGui::GetFrameHeight() + 6.0f, 0.0f);

                {
                    float onAlpha = 1.0f;
                    float offAlpha = 0.35f;
                    ImVec4 base = ImVec4(0.90f, 0.20f, 0.20f, showR ? onAlpha : offAlpha);
                    ImVec4 hover = ImVec4(0.95f, 0.30f, 0.30f, showR ? onAlpha : offAlpha);
                    ImVec4 active = ImVec4(0.80f, 0.15f, 0.15f, showR ? onAlpha : offAlpha);
                    ImGui::pushStyleColor(ImGui::Color::Button, base);
                    ImGui::pushStyleColor(ImGui::Color::ButtonHovered, hover);
                    ImGui::pushStyleColor(ImGui::Color::ButtonActive, active);

                    if (UI::togglePushButton("R", &showR, smallBtn))
                        channelsChanged = true;
                    ImGui::popStyleColor(3);

                    if (ImGui::isItemHovered())
                        ImGui::setTooltip("Toggle Red channel");
                }

                ImGui::sameLine();
                {
                    float onAlpha = 1.0f;
                    float offAlpha = 0.35f;
                    ImVec4 base = ImVec4(0.20f, 0.80f, 0.20f, showG ? onAlpha : offAlpha);
                    ImVec4 hover = ImVec4(0.30f, 0.90f, 0.30f, showG ? onAlpha : offAlpha);
                    ImVec4 active = ImVec4(0.15f, 0.70f, 0.15f, showG ? onAlpha : offAlpha);
                    ImGui::pushStyleColor(ImGui::Color::Button, base);
                    ImGui::pushStyleColor(ImGui::Color::ButtonHovered, hover);
                    ImGui::pushStyleColor(ImGui::Color::ButtonActive, active);

                    if (UI::togglePushButton("G", &showG, smallBtn))
                    {
                        channelsChanged = true;
                    }
                    ImGui::popStyleColor(3);

                    if (ImGui::isItemHovered())
                        ImGui::setTooltip("Toggle Green channel");
                }

                ImGui::sameLine();
                {
                    float onAlpha = 1.0f;
                    float offAlpha = 0.35f;
                    ImVec4 base = ImVec4(0.20f, 0.40f, 0.95f, showB ? onAlpha : offAlpha);
                    ImVec4 hover = ImVec4(0.30f, 0.55f, 1.00f, showB ? onAlpha : offAlpha);
                    ImVec4 active = ImVec4(0.15f, 0.35f, 0.85f, showB ? onAlpha : offAlpha);
                    ImGui::pushStyleColor(ImGui::Color::Button, base);
                    ImGui::pushStyleColor(ImGui::Color::ButtonHovered, hover);
                    ImGui::pushStyleColor(ImGui::Color::ButtonActive, active);

                    if (UI::togglePushButton("B", &showB, smallBtn))
                    {
                        channelsChanged = true;
                    }
                    ImGui::popStyleColor(3);

                    if (ImGui::isItemHovered())
                        ImGui::setTooltip("Toggle Blue channel");
                }

                ImGui::sameLine();
                {
                    ImVec2 const pos = ImGui::GetCursorScreenPos();
                    float const h = ImGui::GetFrameHeight();
                    float const w = smallBtn.x > 0.0f ? smallBtn.x : ImGui::measureText("A").x + ImGui::getStyle().FramePadding.x * 2.0f;
                    ImDrawList* dl = ImGui::GetWindowDrawList();
                    int const cells = 4;
                    float cellW = w / cells;
                    float cellH = h / cells;
                    ImU32 c1 = IM_COL32(200, 200, 200, showA ? 255 : 128);
                    ImU32 c2 = IM_COL32(150, 150, 150, showA ? 255 : 128);

                    for (int y = 0; y < cells; ++y)
                    {
                        for (int x = 0; x < cells; ++x)
                        {
                            bool alt = ((x + y) % 2) == 0;
                            ImVec2 a = ImVec2(pos.x + x * cellW, pos.y + y * cellH);
                            ImVec2 b = ImVec2(pos.x + (x + 1) * cellW, pos.y + (y + 1) * cellH);
                            dl->AddRectFilled(a, b, alt ? c1 : c2);
                        }
                    }
                    ImGui::pushStyleColor(ImGui::Color::Button, ImVec4(0, 0, 0, 0));
                    ImGui::pushStyleColor(ImGui::Color::ButtonHovered, ImVec4(0, 0, 0, 0.10f));
                    ImGui::pushStyleColor(ImGui::Color::ButtonActive, ImVec4(0, 0, 0, 0.20f));

                    if (UI::togglePushButton("A", &showA, ImVec2(w, 0.0f)))
                    {
                        channelsChanged = true;
                    }

                    ImGui::popStyleColor(3);

                    if (ImGui::isItemHovered())
                    {
                        ImGui::setTooltip("Toggle Alpha channel");
                    }
                }

                if (channelsChanged)
                {
                    displayNeedsUpdate = true;
                    frameMasksDirty = true;
                }

                UI::renderVerticalSeparator();

                ImGui::sameLine();

                ImGui::text("Filter:");

                ImGui::sameLine();

                ImGui::setNextItemWidth(120);
                char const* filtLabel = (filterMode == FilterMode::Nearest) ? "Nearest" : "Linear";

                if (ImGui::beginCombo("##filter", filtLabel))
                {
                    bool selN = filterMode == FilterMode::Nearest;
                    bool selL = filterMode == FilterMode::Linear;

                    if (ImGui::selectable("Nearest", selN))
                    {
                        filterMode = FilterMode::Nearest;

                        if (glTextureId)
                        {
                            glBindTexture(GL_TEXTURE_2D, glTextureId);
                            applyFilterParams(glTextureId);
                            glBindTexture(GL_TEXTURE_2D, 0);
                        }

                        if (maskedTextureId)
                        {
                            glBindTexture(GL_TEXTURE_2D, maskedTextureId);
                            applyFilterParams(maskedTextureId);
                            glBindTexture(GL_TEXTURE_2D, 0);
                        }
                    }

                    if (ImGui::selectable("Linear", selL))
                    {
                        filterMode = FilterMode::Linear;

                        if (glTextureId)
                        {
                            glBindTexture(GL_TEXTURE_2D, glTextureId);
                            applyFilterParams(glTextureId);
                            glBindTexture(GL_TEXTURE_2D, 0);
                        }

                        if (maskedTextureId)
                        {
                            glBindTexture(GL_TEXTURE_2D, maskedTextureId);
                            applyFilterParams(maskedTextureId);
                            glBindTexture(GL_TEXTURE_2D, 0);
                        }
                    }

                    ImGui::endCombo();
                }

                if (ImGui::isItemHovered())
                {
                    ImGui::setTooltip("Texture filtering mode");
                }

                if (hasFrameTiming)
                {
                    ImGui::sameLine();

                    UI::renderVerticalSeparator();

                    ImGui::sameLine();

                    onionDropdown.renderToggleSplit(
                        (String("Onion_") + getId()).asPointer(),
                        &onionEnabled,
                        "🧅",
                        [this]()
                        {
                            ImGui::text("Onion Skin");

                            ImGui::separator();

                            char const* modeLabel = (onionMode == OnionMode::Merge) ? "Merge" : "Tint";
                            ImGui::text("Mode:");

                            ImGui::sameLine();

                            if (ImGui::beginCombo("##onion_mode", modeLabel))
                            {
                                bool m = onionMode == OnionMode::Merge;
                                if (ImGui::selectable("Merge", m))
                                {
                                    onionMode = OnionMode::Merge;
                                }

                                bool t = onionMode == OnionMode::Tint;
                                if (ImGui::selectable("Tint", t))
                                {
                                    onionMode = OnionMode::Tint;
                                }

                                ImGui::endCombo();
                            }

                            char const* layerLabel = (onionLayer == OnionLayer::Back) ? "Back" : "Front";
                            ImGui::text("Layer:");

                            ImGui::sameLine();

                            if (ImGui::beginCombo("##onion_layer", layerLabel))
                            {
                                bool b = onionLayer == OnionLayer::Back;
                                if (ImGui::selectable("Back", b))
                                {
                                    onionLayer = OnionLayer::Back;
                                }
                                bool f = onionLayer == OnionLayer::Front;

                                if (ImGui::selectable("Front", f))
                                {
                                    onionLayer = OnionLayer::Front;
                                }

                                ImGui::endCombo();
                            }

                            ImGui::setNextItemWidth(160);
                            ImGui::SliderInt("Opacity", &onionOpacity, 0, 100);

                            float prevCol[4] = {onionPrevColor.x, onionPrevColor.y, onionPrevColor.z, onionPrevColor.w};
                            float nextCol[4] = {onionNextColor.x, onionNextColor.y, onionNextColor.z, onionNextColor.w};

                            if (ImGui::colorEdit4("Previous Color", prevCol, ImGui::ColorEditFlags::NoInputs))
                            {
                                onionPrevColor = ImVec4(prevCol[0], prevCol[1], prevCol[2], prevCol[3]);
                            }

                            if (ImGui::colorEdit4("Next Color", nextCol, ImGui::ColorEditFlags::NoInputs))
                            {
                                onionNextColor = ImVec4(nextCol[0], nextCol[1], nextCol[2], nextCol[3]);
                            }
                        },
                        "Open onion options",
                        "Toggle onion skin");
                }
            }

            // Right-aligned: Views button + Options
            float viewsW = ImGui::measureText("👁 Views").x + style.FramePadding.x * 2.0f;
            float optionsW = ImGui::measureText("$(tools) Options").x + style.FramePadding.x * 2.0f;
            float navW = ImGui::measureText("$(map) Navigator").x + style.FramePadding.x * 2.0f;
            float rightW = navW + style.ItemSpacing.x + viewsW + style.ItemSpacing.x + optionsW;

            float rightStart = ImGui::GetWindowContentRegionMax().x - rightW - ImGui::getStyle().FramePadding.x;
            ImGui::sameLine();
            ImGui::SetCursorPosX(std::max(ImGui::GetCursorPosX(), rightStart));

            UI::togglePushButton("$(map) Navigator", &showNavigator);

            if (ImGui::isItemHovered())
            {
                ImGui::setTooltip("Toggle navigator overlay");
            }

            ImGui::sameLine();

            ImGui::SeparatorEx(ImGuiSeparatorFlags_Vertical);

            ImGui::sameLine();

            renderLocalViewsButton("ImageViewsPopup");

            ImGui::sameLine();

            optionsDropdown.render(
                (String("ImageViewOptions_") + getId()).asPointer(),
                []() -> bool
                {
                    bool pressed = ImGui::button("$(tools) Options");

                    if (ImGui::isItemHovered())
                    {
                        ImGui::setTooltip("Image options");
                    }

                    return pressed;
                },
                [this]()
                {
                    renderOptionsMenu();
                });

            ImGui::sameLine();

            viewOptionsButton.render(
                getId(),
                UI::Codicon::ThreeBars,
                [](SettingsService* settingsService, String const& viewId) -> bool
                {
                    if (settingsService == nullptr)
                    {
                        return false;
                    }

                    String const base = String("ui/views/") + viewId + "/options/";
                    return settingsService->contains(base + "   ") ||
                           settingsService->contains(base + "checkerSize") ||
                           settingsService->contains(base + "checkerColor1") ||
                           settingsService->contains(base + "checkerColor2") ||
                           settingsService->contains(base + "showGrid") ||
                           settingsService->contains(base + "gridStep") ||
                           settingsService->contains(base + "gridColor") ||
                           settingsService->contains(base + "gridThickness");
                });

            if (ImGui::isItemHovered())
            {
                ImGui::setTooltip("View options");
            }

            UI::Toolbar::end();
        }
    }

    void ImageView::renderFramesPanel()
    {
        if (UI::Toolbar::begin("FramesToolBar"))
        {
            bool disabled = !hasFrames || image.frames.isEmpty();
            if (disabled)
            {
                ImGui::beginDisabled(true);
            }

            // First
            if (ImGui::button("⏮️"))
            {
                goToFirstFrame();
            }

            if (ImGui::isItemHovered())
            {
                ImGui::setTooltip("Go to First Frame");
            }

            ImGui::sameLine();

            // Previous
            if (ImGui::button("⬅️"))
            {
                goToPreviousFrame();
            }

            if (ImGui::isItemHovered())
            {
                ImGui::setTooltip("Go to Previous Frame");
            }

            ImGui::sameLine();

            if (hasFrameTiming && ImGui::button(playing ? "⏸️" : "▶️"))
            {
                playPauseAnimation();
            }

            if (hasFrameTiming && ImGui::isItemHovered())
            {
                if (playing)
                {
                    ImGui::setTooltip("Pause Animation");
                }
                else
                {
                    ImGui::setTooltip("Play Animation");
                }
            }

            ImGui::sameLine();

            if (hasFrameTiming && ImGui::button("⏹️"))
            {
                stopAnimation();
            }

            if (hasFrameTiming && ImGui::isItemHovered())
            {
                ImGui::setTooltip("Stop Animation");
            }

            ImGui::sameLine();

            if (ImGui::button("➡️"))
            {
                goToNextFrame();
            }

            if (ImGui::isItemHovered())
            {
                ImGui::setTooltip("Go to Next Frame");
            }

            ImGui::sameLine();

            if (ImGui::button("⏭️"))
            {
                goToLastFrame();
            }

            if (ImGui::isItemHovered())
            {
                ImGui::setTooltip("Go to Last Frame");
            }

            ImGui::sameLine();

            ImGui::SeparatorEx(ImGuiSeparatorFlags_Vertical);

            ImGui::sameLine();

            ImGui::text("Frame:");

            ImGui::sameLine();

            ImGui::setNextItemWidth(70.0f);

            if (!frameIndexEditing)
            {
                int oneBased = (int)currentFrame + 1;
                frameIndexInput = StringUtilities::toString(oneBased);
            }

            ImGui::InputTextFlags flags = ImGui::InputTextFlags::CharsDecimal |
                                          ImGui::InputTextFlags::EnterReturnsTrue |
                                          ImGui::InputTextFlags::AutoSelectAll;
            if (ImGui::inputText("##frame_index", frameIndexInput, flags))
            {
                // Enter pressed -> validate
                int idx = StringUtilities::tryParseInt32(StringView(frameIndexInput)).getValueOr(0);
                idx = std::clamp(idx, 1, (int)std::max<usize>(1, image.frames.getCount()));
                usize newFrame = (usize)(idx - 1);

                if (newFrame != currentFrame && newFrame < image.frames.getCount())
                {
                    currentFrame = newFrame;
                    imageBuffer = image.frames[currentFrame].image;
                    playing = false;
                    displayNeedsUpdate = true;
                    histogramNeedsUpdate = true;
                    scrollToCurrentFrameRequested = true;
                }

                frameIndexEditing = false;
            }

            else if (ImGui::isItemActive())
            {
                frameIndexEditing = true;
            }

            ImGui::sameLine();

            {
                float const frameH = ImGui::GetFrameHeight();
                float const trackW = 200.0f;
                float const trackH = std::max(4.0f, frameH * 0.25f);
                ImVec2 const pos0 = ImGui::GetCursorScreenPos();
                ImVec2 const trkMin = ImVec2(pos0.x, pos0.y + (frameH - trackH) * 0.5f);
                ImVec2 const trkMax = ImVec2(pos0.x + trackW, pos0.y + (frameH + trackH) * 0.5f);
                int const framesCount = (int)std::max<usize>(1, image.frames.getCount());
                bool const useTime = hasFrameTiming && framesCount > 0;

                float t = 0.0f;
                int totalDurationMs = 0;
                if (useTime)
                {
                    for (int i = 0; i < framesCount; ++i)
                    {
                        totalDurationMs += std::max(1, image.frames[i].durationMs.getValueOr(0));
                    }
                    int curMs = 0;

                    for (int j = 0; j < (int)currentFrame && j < framesCount; ++j)
                    {
                        curMs += std::max(1, image.frames[j].durationMs.getValueOr(0));
                    }
                    int curFrameDurMs = std::max(1, image.frames[(int)std::min<usize>(currentFrame, image.frames.getCount() - 1)].durationMs.getValueOr(0));
                    int inFrameMs = (int)std::round(std::clamp(frameTimer, 0.0f, (float)curFrameDurMs / 1000.0f) * 1000.0f);
                    int nowMs = std::clamp(curMs + inFrameMs, 0, std::max(1, totalDurationMs) - 1);
                    t = (std::max(1, totalDurationMs) > 1) ? ((float)nowMs / (float)std::max(1, totalDurationMs - 1)) : 0.0f;
                }
                else
                {
                    t = (framesCount > 1) ? (float)currentFrame / (float)(framesCount - 1) : 0.0f;
                }
                ImDrawList* dl = ImGui::GetWindowDrawList();
                ImU32 const trackCol = ImGui::getColorU32(ImGui::Color::FrameBg);
                dl->AddRectFilled(trkMin, trkMax, trackCol, trackH * 0.5f);
                ImGui::invisibleButton("##frame_scrub", ImVec2(trackW, frameH));
                if (ImGui::isItemActive() || (ImGui::isItemHovered() && ImGui::isMouseDown(ImGui::MouseButton::Left)))
                {
                    float mx = std::clamp(ImGui::GetIO().MousePos.x, trkMin.x, trkMax.x);
                    float nt = (trackW > 0.0f) ? ((mx - trkMin.x) / trackW) : 0.0f;

                    if (useTime)
                    {
                        int targetMs = (int)std::round(nt * (float)std::max(0, totalDurationMs - 1));
                        int acc = 0;
                        usize newFrame = 0;
                        int inFrameMs = 0;
                        for (int i = 0; i < framesCount; ++i)
                        {
                            int dur = std::max(1, image.frames[i].durationMs.getValueOr(0));

                            if (targetMs < acc + dur)
                            {
                                newFrame = (usize)i;
                                inFrameMs = targetMs - acc;
                                break;
                            }
                            acc += dur;
                            newFrame = (usize)i;
                            inFrameMs = dur - 1;
                        }

                        bool frameChanged = (newFrame != currentFrame);
                        currentFrame = newFrame;
                        frameTimer = std::clamp((float)inFrameMs / 1000.0f, 0.0f, (float)std::max(1, image.frames[(int)newFrame].durationMs.getValueOr(0)) / 1000.0f);
                        imageBuffer = image.frames[currentFrame].image;
                        int oneBasedNow = (int)currentFrame + 1;
                        frameIndexInput = StringUtilities::toString(oneBasedNow);
                        playing = false;
                        displayNeedsUpdate = true;
                        histogramNeedsUpdate = true;
                        scrollToCurrentFrameRequested = true;

                        float secsTip = (float)targetMs / 1000.0f;
                        char tip[64];
                        snprintf(tip, sizeof(tip), "Time: %.3f s (Frame %d/%d)", secsTip, (int)newFrame + 1, framesCount);
                        ImGui::setTooltip(tip);
                    }
                    else
                    {
                        int idx = (int)std::round(nt * (float)(framesCount - 1));
                        idx = std::clamp(idx, 0, std::max(0, framesCount - 1));
                        usize newFrame = (usize)idx;
                        if (newFrame != currentFrame && newFrame < image.frames.getCount())
                        {
                            currentFrame = newFrame;
                            imageBuffer = image.frames[currentFrame].image;
                            int oneBasedNow = (int)currentFrame + 1;
                            frameIndexInput = StringUtilities::toString(oneBasedNow);
                            playing = false;
                            displayNeedsUpdate = true;
                            histogramNeedsUpdate = true;
                            scrollToCurrentFrameRequested = true;
                        }
                    }
                }
                float const cx = trkMin.x + t * trackW;
                float const cy = pos0.y + frameH * 0.5f;
                float const r = 6.0f;
                ImU32 const grabCol = ImGui::getColorU32(ImGui::isItemActive() ? ImGui::Color::SliderGrabActive : ImGui::Color::SliderGrab);
                dl->AddCircleFilled(ImVec2(cx, cy), r, grabCol, 20);
            }

            ImGui::sameLine();

            if (hasFrameTiming && UI::togglePushButton("🔁", &loop))
            {
            }

            if (ImGui::isItemHovered())
            {
                ImGui::setTooltip("Loop");
            }

            ImGui::sameLine();

            // Speed combo
            if (hasFrameTiming)
            {
                char const* speedLabel = nullptr;

                float speeds[] = {
                    0.25f,
                    0.5f,
                    1.0f,
                    1.5f,
                    2.0f,
                    3.0f,
                };

                char const* speedNames[] = {
                    "Playback Speed 0.25x",
                    "Playback Speed 0.5x",
                    "Playback Speed 1x",
                    "Playback Speed 1.5x",
                    "Playback Speed 2x",
                    "Playback Speed 3x",
                };

                for (int i = 0; i < 6; ++i)
                {
                    if (fabsf(speed - speeds[i]) < 0.001f)
                    {
                        speedLabel = speedNames[i];
                    }
                }

                if (!speedLabel)
                {
                    speedLabel = "Playback Speed";
                }

                // Fit the combo to its label width + arrow button width
                {
                    ImGuiStyle const& s = ImGui::getStyle();
                    float const labelW = ImGui::measureText(speedLabel).x;
                    float const arrowW = ImGui::GetFrameHeight();
                    ImGui::setNextItemWidth(labelW + s.FramePadding.x * 2.0f + arrowW);
                }
                if (ImGui::beginCombo("##frames_speed", speedLabel))
                {
                    for (int i = 0; i < 6; ++i)
                    {
                        bool sel = fabsf(speed - speeds[i]) < 0.001f;
                        if (ImGui::selectable(speedNames[i], sel))
                        {
                            speed = speeds[i];
                        }
                    }
                    ImGui::endCombo();
                }
            }

            if (disabled)
            {
                ImGui::endDisabled();
            }

            ImGui::sameLine();

            ImGui::SeparatorEx(ImGuiSeparatorFlags_Vertical);

            ImGui::sameLine();

            framesOptionsDropdown.render(
                (String("FramesOptions_") + getId()).asPointer(),
                []() -> bool
                {
                    bool pressed = ImGui::button("$(tools) Options");

                    if (ImGui::isItemHovered())
                    {
                        ImGui::setTooltip("Frames options");
                    }

                    return pressed;
                },
                [this]()
                {
                    SettingsService* settingsService = MOSAIC_SERVICE(ViewSettingsService) ? MOSAIC_SERVICE(ViewSettingsService)->getStore() : nullptr;
                    UI::ViewSettings vs(settingsService, String("ui/views/") + getId() + "/");

                    ImGui::text("Frames");
                    ImGui::setNextItemWidth(160);

                    if (ImGui::SliderInt("Thumbnail Size", &framesThumbSize, 32, 256))
                    {
                        vs.set("frames/thumbSize", framesThumbSize);
                    }

                    ImGui::separator();

                    bool labelsEnabled = (framesLabelPosition != FramesLabelPosition::None);

                    if (ImGui::checkbox("Show Labels", &labelsEnabled))
                    {
                        framesLabelPosition = labelsEnabled ? FramesLabelPosition::Bottom : FramesLabelPosition::None;
                    }

                    if (labelsEnabled)
                    {
                        ImGui::text("Label Position:");

                        ImGui::sameLine();

                        char const* pos = framesLabelPosition == FramesLabelPosition::Top ? "Top" : "Bottom";
                        if (ImGui::beginCombo("##frames_pos", pos))
                        {
                            bool t = framesLabelPosition == FramesLabelPosition::Top;

                            if (ImGui::selectable("Top", t))
                            {
                                framesLabelPosition = FramesLabelPosition::Top;
                            }

                            bool b = framesLabelPosition == FramesLabelPosition::Bottom;

                            if (ImGui::selectable("Bottom", b))
                            {
                                framesLabelPosition = FramesLabelPosition::Bottom;
                            }

                            ImGui::endCombo();
                        }

                        ImGui::text("Label Mode:");
                        ImGui::sameLine();
                        // Display only two choices: Index and Details.
                        // Details maps to Time for animated content, Resolution otherwise.
                        char const* selectedLabel = (framesLabelMode == FramesLabelMode::Index) ? "Index" : "Details";
                        if (ImGui::beginCombo("##frames_mode", selectedLabel))
                        {
                            bool selIndex = (framesLabelMode == FramesLabelMode::Index);

                            if (ImGui::selectable("Index", selIndex))
                            {
                                framesLabelMode = FramesLabelMode::Index;
                            }
                            char const* detailsName = hasFrameTiming ? "Time" : "Resolution";
                            bool selDetails = hasFrameTiming ? (framesLabelMode == FramesLabelMode::Time)
                                                             : (framesLabelMode == FramesLabelMode::Resolution);

                            if (ImGui::selectable(detailsName, selDetails))
                            {
                                framesLabelMode = hasFrameTiming ? FramesLabelMode::Time : FramesLabelMode::Resolution;
                            }
                            ImGui::endCombo();
                        }
                    }
                });

            UI::Toolbar::end();
        }

        if (!hasFrames || image.frames.isEmpty())
        {
            ImGui::text("No frames");
            return;
        }

        ensureAnimatedFrameTextures();

        float thumbSize = (float)std::clamp(framesThumbSize, 32, 256);
        float spacing = 8.0f;
        int count = (int)image.frames.getCount();

        float const labelH = (framesLabelPosition == FramesLabelPosition::None) ? 0.0f : ImGui::GetTextLineHeight();
        float const padY = spacing * 0.5f; // matches table cell padding set below
        float const rowHeight = std::ceil(thumbSize + labelH + padY * 2.0f);

        // Allow horizontal scrollbar for thumbnails as needed
        ImVec2 const avail = ImGui::getContentSize();
        bool const horizontal = (avail.x >= avail.y);
        float const availH = avail.y;
        ImGui::pushStyleVar(ImGui::StyleVar::WindowPadding, ImVec2(ImGui::getStyle().WindowPadding.x, 0.0f));
        ImGui::beginChild("FramesStrip", ImVec2(0, availH), ImGui::ChildFlags::None, horizontal ? ImGui::WindowFlags::HorizontalScrollbar : ImGui::WindowFlags::None);
        ImGui::pushStyleVar(ImGui::StyleVar::CellPadding, ImVec2(spacing * 0.5f, padY));
        if (horizontal)
        {
            int cols = std::max(1, count);
            float const tableHeight = rowHeight + ImGui::getStyle().ScrollbarSize;
            if (ImGui::beginTable("frames_table", cols, ImGui::TableFlags::SizingFixedFit | ImGui::TableFlags::ScrollX, ImVec2(0.0f, tableHeight)))
            {
                if (framesDragSelecting && !ImGui::isMouseDown(ImGui::MouseButton::Left))
                {
                    framesDragSelecting = false;
                }
                ImGui::tableNextRow(ImGui::TableRowFlags::None, rowHeight);
                for (int i = 0; i < count; ++i)
                {
                    ImGui::tableSetColumnIndex(i);

                    ImVec2 cellTop = ImGui::GetCursorScreenPos();
                    ImVec2 imagePos = cellTop;
                    ImVec2 size(thumbSize, thumbSize);
                    ImDrawList* dl = ImGui::GetWindowDrawList();

                    if (framesLabelPosition == FramesLabelPosition::Top)
                    {
                        char lbl[64];
                        if (framesLabelMode == FramesLabelMode::Index)
                        {
                            snprintf(lbl, sizeof(lbl), "%d", i + 1);
                        }
                        else if (framesLabelMode == FramesLabelMode::Time)
                        {
                            int ms = std::max(1, image.frames[i].durationMs.getValueOr(0));
                            float secs = ms / 1000.0f;
                            snprintf(lbl, sizeof(lbl), hasFrameTiming ? "%.3f s" : "%d", hasFrameTiming ? secs : (i + 1));
                        }
                        else
                        {
                            Data::ImageBuffer const& fi = image.frames[i].image;
                            int bpp = fi.channels * fi.bitDepth;
                            snprintf(lbl, sizeof(lbl), "%dx%d, %d bpp", fi.width, fi.height, bpp);
                        }
                        float tw = ImGui::measureText(lbl).x;
                        float startX = imagePos.x + (size.x - tw) * 0.5f;
                        ImGui::setCursorScreenPos(ImVec2(startX, cellTop.y));
                        ImGui::pushStyleVar(ImGui::StyleVar::ItemSpacing, ImVec2(ImGui::getStyle().ItemSpacing.x, 0.0f));
                        ImGui::text(lbl);
                        ImGui::popStyleVar();
                        imagePos.y += labelH;
                    }

                    if (backgroundMode == BackgroundMode::Transparent)
                    {
                        // No background
                    }
                    else if (backgroundMode == BackgroundMode::Checkered)
                    {
                        int const sizePx = std::max(2, checkerSize);
                        for (float y = imagePos.y; y < imagePos.y + size.y; y += sizePx)
                        {
                            for (float x = imagePos.x; x < imagePos.x + size.x; x += sizePx)
                            {
                                bool const alt = (static_cast<int>((x - imagePos.x) / sizePx) + static_cast<int>((y - imagePos.y) / sizePx)) % 2 == 0;
                                dl->AddRectFilled(ImVec2(x, y), ImVec2(std::min(x + sizePx, imagePos.x + size.x), std::min(y + sizePx, imagePos.y + size.y)), alt ? checkerColor1 : checkerColor2);
                            }
                        }
                    }
                    else if (backgroundMode == BackgroundMode::Filled)
                    {
                        dl->AddRectFilled(imagePos, ImVec2(imagePos.x + size.x, imagePos.y + size.y), bgFillColor);
                    }
                    else if (backgroundMode == BackgroundMode::Slashed)
                    {
                        drawSlashedBackground(dl, imagePos, ImVec2(imagePos.x + size.x, imagePos.y + size.y), IM_COL32(255, 255, 255, 255), IM_COL32(180, 180, 180, 255), (float)slashThickness, slashDirection);
                    }

                    GLuint tex = (GLuint)((i < (int)animatedFrameTextures.getCount()) ? animatedFrameTextures[i] : 0u);

                    if (tex != 0)
                    {
                        int fw = std::max(1, image.frames[i].image.width);
                        int fh = std::max(1, image.frames[i].image.height);
                        float scale = std::min(size.x / (float)fw, size.y / (float)fh);
                        ImVec2 inner(size.x, size.y);
                        inner.x = fw * scale;
                        inner.y = fh * scale;
                        ImVec2 ip = ImVec2(imagePos.x + (size.x - inner.x) * 0.5f, imagePos.y + (size.y - inner.y) * 0.5f);
                        ImGui::setCursorScreenPos(ip);
                        ImGui::Image((ImTextureID)(uintptr_t)tex, inner);
                    }
                    else
                    {
                        ImGui::setCursorScreenPos(imagePos);
                        ImGui::dummy(size);
                    }

                    // border drawn after button/tooltip block using actual hover state

                    if (framesLabelPosition == FramesLabelPosition::Bottom)
                    {
                        char lbl[64];
                        if (framesLabelMode == FramesLabelMode::Index)
                        {
                            snprintf(lbl, sizeof(lbl), "%d", i + 1);
                        }
                        else if (framesLabelMode == FramesLabelMode::Time)
                        {
                            int ms = std::max(1, image.frames[i].durationMs.getValueOr(0));
                            float secs = ms / 1000.0f;
                            snprintf(lbl, sizeof(lbl), hasFrameTiming ? "%.3f s" : "%d", hasFrameTiming ? secs : (i + 1));
                        }
                        else
                        {
                            Data::ImageBuffer const& fi = image.frames[i].image;
                            int bpp = fi.channels * fi.bitDepth;
                            snprintf(lbl, sizeof(lbl), "%dx%d, %d bpp", fi.width, fi.height, bpp);
                        }

                        float tw = ImGui::measureText(lbl).x;
                        float startX = imagePos.x + (size.x - tw) * 0.5f;
                        ImGui::setCursorScreenPos(ImVec2(startX, imagePos.y + size.y));
                        ImGui::pushStyleVar(ImGui::StyleVar::ItemSpacing, ImVec2(ImGui::getStyle().ItemSpacing.x, 0.0f));
                        ImGui::text(lbl);
                        ImGui::popStyleVar();
                    }

                    ImGui::setCursorScreenPos(imagePos);

                    if (ImGui::invisibleButton((String("frame_") + StringUtilities::toString(i)).asPointer(), size))
                    {
                        setFrame((usize)i);
                        playing = false;
                    }
                    else
                    {
                        if (ImGui::isItemHovered() && ImGui::isMouseClicked(ImGui::MouseButton::Left))
                        {
                            framesDragSelecting = true;
                            setFrame((usize)i);
                            playing = false;
                        }
                    }

                    if (framesDragSelecting && ImGui::isMouseDown(ImGui::MouseButton::Left))
                    {
                        ImVec2 mp = ImGui::GetIO().MousePos;
                        if (mp.x >= imagePos.x && mp.x < imagePos.x + size.x && mp.y >= imagePos.y && mp.y < imagePos.y + size.y)
                        {
                            if (currentFrame != (usize)i)
                            {
                                setFrame((usize)i);
                                playing = false;
                            }
                        }
                    }

                    if (ImGui::isItemHovered())
                    {
                        if (hasFrameTiming)
                        {
                            char tip[128];
                            snprintf(tip, sizeof(tip), "Frame: %d\nDuration: %d ms", i + 1, std::max(0, image.frames[i].durationMs.getValueOr(0)));
                            ImGui::setTooltip(tip);
                        }
                        else
                        {
                            Data::ImageBuffer const& fi = image.frames[i].image;
                            int bpp = fi.channels * fi.bitDepth;

                            char tip[128];
                            snprintf(tip, sizeof(tip), "Frame: %d\nSize: %dx%d\nFormat: %d bpp", i + 1, fi.width, fi.height, bpp);
                            ImGui::setTooltip(tip);
                        }
                    }

                    bool selected = (currentFrame == (usize)i);
                    bool hovered = ImGui::isItemHovered();
                    ImU32 borderCol = selected ? ImGui::getColorU32(Theme::Accent()) : (hovered ? ImGui::getColorU32(ImGui::Color::Text) : ImGui::getColorU32(ImGui::Color::Border));
                    float borderThick = selected ? 3.0f : (hovered ? 2.0f : 1.0f);
                    dl->AddRect(imagePos, ImVec2(imagePos.x + size.x, imagePos.y + size.y), borderCol, 0.0f, 0, borderThick);

                    if (scrollToCurrentFrameRequested && i == (int)currentFrame)
                    {
                        ImGui::SetScrollHereX(0.5f);
                        scrollToCurrentFrameRequested = false;
                    }
                }

                ImGui::endTable();
            }
        }
        else
        {
            if (ImGui::beginTable("frames_table", 1, ImGui::TableFlags::SizingFixedFit, ImVec2(0.0f, 0.0f)))
            {
                if (framesDragSelecting && !ImGui::isMouseDown(ImGui::MouseButton::Left))
                {
                    framesDragSelecting = false;
                }
                for (int i = 0; i < count; ++i)
                {
                    ImGui::tableNextRow(ImGui::TableRowFlags::None, rowHeight);
                    ImGui::tableSetColumnIndex(0);

                    ImVec2 cellTop = ImGui::GetCursorScreenPos();
                    ImVec2 imagePos = cellTop;
                    ImVec2 size(thumbSize, thumbSize);
                    ImDrawList* dl = ImGui::GetWindowDrawList();

                    if (framesLabelPosition == FramesLabelPosition::Top)
                    {
                        char lbl[32];
                        if (framesLabelMode == FramesLabelMode::Time)
                        {
                            int ms = std::max(1, image.frames[i].durationMs.getValueOr(0));
                            float secs = ms / 1000.0f;
                            snprintf(lbl, sizeof(lbl), "%.3f s", secs);
                        }
                        else
                        {
                            snprintf(lbl, sizeof(lbl), "%d", i + 1);
                        }
                        float tw = ImGui::measureText(lbl).x;
                        float startX = imagePos.x + (size.x - tw) * 0.5f;
                        ImGui::setCursorScreenPos(ImVec2(startX, cellTop.y));
                        ImGui::pushStyleVar(ImGui::StyleVar::ItemSpacing, ImVec2(ImGui::getStyle().ItemSpacing.x, 0.0f));
                        ImGui::text(lbl);
                        ImGui::popStyleVar();
                        imagePos.y += labelH;
                    }

                    if (backgroundMode == BackgroundMode::Transparent)
                    {
                        // No background
                    }
                    else if (backgroundMode == BackgroundMode::Checkered)
                    {
                        int const sizePx = std::max(2, checkerSize);
                        for (float y = imagePos.y; y < imagePos.y + size.y; y += sizePx)
                        {
                            for (float x = imagePos.x; x < imagePos.x + size.x; x += sizePx)
                            {
                                bool const alt = (static_cast<int>((x - imagePos.x) / sizePx) + static_cast<int>((y - imagePos.y) / sizePx)) % 2 == 0;
                                dl->AddRectFilled(ImVec2(x, y), ImVec2(std::min(x + sizePx, imagePos.x + size.x), std::min(y + sizePx, imagePos.y + size.y)), alt ? checkerColor1 : checkerColor2);
                            }
                        }
                    }
                    else if (backgroundMode == BackgroundMode::Filled)
                    {
                        dl->AddRectFilled(imagePos, ImVec2(imagePos.x + size.x, imagePos.y + size.y), bgFillColor);
                    }
                    else if (backgroundMode == BackgroundMode::Slashed)
                    {
                        drawSlashedBackground(dl, imagePos, ImVec2(imagePos.x + size.x, imagePos.y + size.y), IM_COL32(255, 255, 255, 255), IM_COL32(180, 180, 180, 255), (float)slashThickness, slashDirection);
                    }

                    GLuint tex = (GLuint)((i < (int)animatedFrameTextures.getCount()) ? animatedFrameTextures[i] : 0u);

                    if (tex != 0)
                    {
                        int fw = std::max(1, image.frames[i].image.width);
                        int fh = std::max(1, image.frames[i].image.height);
                        float scale = std::min(size.x / (float)fw, size.y / (float)fh);
                        ImVec2 inner(size.x, size.y);
                        inner.x = fw * scale;
                        inner.y = fh * scale;
                        ImVec2 ip = ImVec2(imagePos.x + (size.x - inner.x) * 0.5f, imagePos.y + (size.y - inner.y) * 0.5f);
                        ImGui::setCursorScreenPos(ip);
                        ImGui::Image((ImTextureID)(uintptr_t)tex, inner);
                    }
                    else
                    {
                        ImGui::setCursorScreenPos(imagePos);
                        ImGui::dummy(size);
                    }

                    bool selected = (currentFrame == (usize)i);
                    ImVec2 mpForBorder = ImGui::GetIO().MousePos;
                    bool hoveredRectForBorder = mpForBorder.x >= imagePos.x && mpForBorder.x <= imagePos.x + size.x && mpForBorder.y >= imagePos.y && mpForBorder.y <= imagePos.y + size.y;
                    ImU32 border;

                    if (selected)
                    {
                        border = ImGui::getColorU32(Theme::Accent());
                    }
                    else
                    {
                        ImVec4 bc = ImGui::getStyleColorVec4(ImGui::Color::Border);
                        if (hoveredRectForBorder)
                        {
                            bc.x = std::min(1.0f, bc.x + 0.30f);
                            bc.y = std::min(1.0f, bc.y + 0.30f);
                            bc.z = std::min(1.0f, bc.z + 0.30f);
                        }
                        border = ImGui::getColorU32(bc);
                    }
                    dl->AddRect(imagePos, ImVec2(imagePos.x + size.x, imagePos.y + size.y), border, 0.0f, 0, selected ? 3.0f : 1.0f);

                    if (framesLabelPosition == FramesLabelPosition::Bottom)
                    {
                        char lbl[32];
                        if (framesLabelMode == FramesLabelMode::Time)
                        {
                            int ms = std::max(1, image.frames[i].durationMs.getValueOr(0));
                            float secs = ms / 1000.0f;
                            snprintf(lbl, sizeof(lbl), "%.3f s", secs);
                        }
                        else
                        {
                            snprintf(lbl, sizeof(lbl), "%d", i + 1);
                        }
                        float tw = ImGui::measureText(lbl).x;
                        float startX = imagePos.x + (size.x - tw) * 0.5f;
                        ImGui::setCursorScreenPos(ImVec2(startX, imagePos.y + size.y));
                        ImGui::pushStyleVar(ImGui::StyleVar::ItemSpacing, ImVec2(ImGui::getStyle().ItemSpacing.x, 0.0f));
                        ImGui::text(lbl);
                        ImGui::popStyleVar();
                    }

                    ImGui::setCursorScreenPos(imagePos);

                    if (ImGui::invisibleButton((String("frame_") + StringUtilities::toString(i)).asPointer(), size))
                    {
                        setFrame((usize)i);
                        playing = false;
                    }
                    else
                    {
                        if (ImGui::isItemHovered() && ImGui::isMouseClicked(ImGui::MouseButton::Left))
                        {
                            framesDragSelecting = true;
                            setFrame((usize)i);
                            playing = false;
                        }
                    }

                    if (framesDragSelecting && ImGui::isMouseDown(ImGui::MouseButton::Left))
                    {
                        ImVec2 mp = ImGui::GetIO().MousePos;
                        if (mp.x >= imagePos.x && mp.x < imagePos.x + size.x && mp.y >= imagePos.y && mp.y < imagePos.y + size.y)
                        {
                            if (currentFrame != (usize)i)
                            {
                                setFrame((usize)i);
                                playing = false;
                            }
                        }
                    }

                    if (ImGui::isItemHovered())
                    {
                        char tip[128];
                        snprintf(tip, sizeof(tip), "Frame number: %d\nDuration (milliseconds): %d", i + 1, std::max(0, image.frames[i].durationMs.getValueOr(0)));
                        ImGui::setTooltip(tip);
                    }

                    if (scrollToCurrentFrameRequested && i == (int)currentFrame)
                    {
                        ImGui::SetScrollHereY(0.5f);
                        scrollToCurrentFrameRequested = false;
                    }
                }

                ImGui::endTable();
            }
        }

        ImGui::popStyleVar();
        ImGui::popStyleVar();
        ImGui::endChild();
    }

    void ImageView::ensureAnimatedFrameTextures()
    {
        if (!hasFrames)
        {
            return;
        }

        if (!animatedFrameTextures.isEmpty())
        {
            return;
        }

        auto& dataService = getService<Data::DataService>();
        auto decoderOption = dataService.getResourceDecoder(getResourceId());
        if (!decoderOption.hasValue())
        {
            return;
        }

        ImageDecoder* imageDecoder = dynamic_cast<ImageDecoder*>(decoderOption.getValue());
        if (imageDecoder == nullptr)
        {
            return;
        }

        animatedFrameTextures.resize(image.frames.getCount(), 0u);

        for (usize i = 0; i < image.frames.getCount(); ++i)
        {
            auto const& f = image.frames[i].image;

            Data::PixelFormat pixelFormat;
            Vector<uint8> pixels = getFramePixels(i, pixelFormat);

            if (pixels.isEmpty())
            {
                animatedFrameTextures[i] = 0;
                continue;
            }

            GLint internalFormat = GL_RGBA;
            GLenum glFormat = GL_RGBA;

            switch (pixelFormat)
            {
                case Data::PixelFormat::RGB8:
                    internalFormat = GL_RGB;
                    glFormat = GL_RGB;
                    break;
                case Data::PixelFormat::RGBA8:
                    internalFormat = GL_RGBA;
                    glFormat = GL_RGBA;
                    break;
                case Data::PixelFormat::Gray8:
                    internalFormat = GL_RED;
                    glFormat = GL_RED;
                    break;
                default:
                    internalFormat = GL_RGBA;
                    glFormat = GL_RGBA;
                    break;
            }

            GLuint id = 0;
            glGenTextures(1, &id);
            glBindTexture(GL_TEXTURE_2D, id);
            applyFilterParams(id);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, f.width, f.height, 0, glFormat, GL_UNSIGNED_BYTE, pixels.asPointer());
            glBindTexture(GL_TEXTURE_2D, 0);
            animatedFrameTextures[i] = id;
        }
    }

    void ImageView::destroyAnimatedFrameTextures()
    {
        for (auto& id : animatedFrameTextures)
        {
            if (id != 0)
            {
                GLuint t = id;
                glDeleteTextures(1, &t);
            }
        }

        animatedFrameTextures.removeAll();

        for (auto& id : maskedAnimatedFrameTextures)
        {
            if (id != 0)
            {
                GLuint t = id;
                glDeleteTextures(1, &t);
            }
        }

        maskedAnimatedFrameTextures.removeAll();
        frameMasksDirty = true;
    }

    void ImageView::advanceAnimation(float deltaSeconds)
    {
        if (!animated || image.frames.isEmpty() || !playing)
        {
            return;
        }

        int ms = std::max(1, image.frames[currentFrame].durationMs.getValueOr(0));
        float frameDuration = ms / 1000.0f;
        frameTimer += deltaSeconds * std::max(0.001f, speed);

        if (frameTimer >= frameDuration)
        {
            frameTimer -= frameDuration;
            currentFrame++;

            if (currentFrame >= image.frames.getCount())
            {
                if (loop)
                {
                    currentFrame = 0;
                }
                else
                {
                    currentFrame = image.frames.getCount() - 1;
                    playing = false;
                }
            }

            imageBuffer = image.frames[currentFrame].image;
            textureWidth = imageBuffer.width;
            textureHeight = imageBuffer.height;
            displayNeedsUpdate = true;
            histogramNeedsUpdate = true;
            scrollToCurrentFrameRequested = true;
        }
    }

    void ImageView::updateMaskedAnimatedFrameTextures()
    {
        if (!hasFrames)
        {
            return;
        }

        if (animatedFrameTextures.isEmpty())
        {
            return;
        }

        if (showR && showG && showB && showA)
        {
            // No mask needed
            for (auto& t : maskedAnimatedFrameTextures)
            {
                if (t)
                {
                    GLuint id = t;
                    glDeleteTextures(1, &id);
                }
            }

            maskedAnimatedFrameTextures.removeAll();
            frameMasksDirty = false;
            return;
        }

        if (!frameMasksDirty && maskedAnimatedFrameTextures.getCount() == animatedFrameTextures.getCount())
        {
            return;
        }

        maskedAnimatedFrameTextures.resize(animatedFrameTextures.getCount(), 0u);

        for (usize i = 0; i < animatedFrameTextures.getCount(); ++i)
        {
            GLuint src = animatedFrameTextures[i];
            if (src == 0)
            {
                continue;
            }

            GLuint masked = renderMaskToTexture(src, image.frames[i].image.width, image.frames[i].image.height);
            maskedAnimatedFrameTextures[i] = masked;
        }

        frameMasksDirty = false;
    }

    void ImageView::renderStatusBar()
    {
        float const statusBarHeight = ImGui::GetFrameHeight() + ImGui::getStyle().FramePadding.y * 0.5f;
        ImGui::beginChild("ImageStatusBar", ImVec2(0, statusBarHeight), ImGui::ChildFlags::None, ImGui::WindowFlags::NoScrollbar | ImGui::WindowFlags::NoScrollWithMouse | ImGui::WindowFlags::NoNav);
        ImGui::alignTextToFramePadding();
        ImVec4 const lblCol = ImGui::getStyleColorVec4(ImGui::Color::TextDisabled);
        bool const hasCoord = mouseOverImage && textureWidth > 0 && textureHeight > 0 && mousePixelX >= 0 && mousePixelY >= 0;

        bool first = true;
        auto sep = [&]()
        {
            if (!first)
            {
                ImGui::sameLine();

                ImGui::pushStyleColor(ImGui::Color::Text, lblCol);
                ImGui::text("|");
                ImGui::popStyleColor();
            }

            first = false;
            ImGui::sameLine();
        };

        char wb[16];
        char hb[16];
        snprintf(wb, sizeof(wb), "%d", textureWidth);
        snprintf(hb, sizeof(hb), "%d", textureHeight);

        sep();

        ImGui::pushStyleColor(ImGui::Color::Text, lblCol);
        ImGui::text("W");
        ImGui::popStyleColor();

        ImGui::sameLine();

        ImGui::text(wb);

        ImGui::sameLine();

        ImGui::pushStyleColor(ImGui::Color::Text, lblCol);
        ImGui::text("H");
        ImGui::popStyleColor();

        ImGui::sameLine();

        ImGui::text(hb);

        if (hasCoord)
        {
            auto pixels = samplePixelRGBAAt(mousePixelX, mousePixelY);
            char xb[16], yb[16], rb[16], gb[16], bb[16], ab[16], hex[24];
            snprintf(xb, sizeof(xb), "%d", mousePixelX);
            snprintf(yb, sizeof(yb), "%d", mousePixelY);
            snprintf(rb, sizeof(rb), "%d", (int)pixels[0]);
            snprintf(gb, sizeof(gb), "%d", (int)pixels[1]);
            snprintf(bb, sizeof(bb), "%d", (int)pixels[2]);
            snprintf(ab, sizeof(ab), "%d", (int)pixels[3]);
            snprintf(hex, sizeof(hex), "#%02X%02X%02X%02X", pixels[0], pixels[1], pixels[2], pixels[3]);

            sep();

            ImGui::pushStyleColor(ImGui::Color::Text, lblCol);
            ImGui::text("X");
            ImGui::popStyleColor();

            ImGui::sameLine();

            ImGui::text(xb);

            ImGui::sameLine();

            ImGui::pushStyleColor(ImGui::Color::Text, lblCol);
            ImGui::text("Y");
            ImGui::popStyleColor();

            ImGui::sameLine();

            ImGui::text(yb);

            sep();
            {
                ImVec2 const swSize(ImGui::GetFrameHeight() * 1.4f, ImGui::GetFrameHeight() * 0.8f);
                ImVec2 const swPos = ImGui::GetCursorScreenPos();

                ImDrawList* dl = ImGui::GetWindowDrawList();

                drawAlphaChecker(dl, swPos, swSize, 4);

                ImU32 over = IM_COL32(pixels[0], pixels[1], pixels[2], pixels[3]);
                dl->AddRectFilled(swPos, ImVec2(swPos.x + swSize.x, swPos.y + swSize.y), over);
                dl->AddRect(swPos, ImVec2(swPos.x + swSize.x, swPos.y + swSize.y), IM_COL32(60, 60, 60, 255));

                ImGui::invisibleButton("##sb_color", swSize);
            }

            ImGui::sameLine();

            ImGui::pushStyleColor(ImGui::Color::Text, lblCol);
            ImGui::text("R");
            ImGui::popStyleColor();

            ImGui::sameLine();

            ImGui::text(rb);

            ImGui::sameLine();

            ImGui::pushStyleColor(ImGui::Color::Text, lblCol);
            ImGui::text("G");
            ImGui::popStyleColor();

            ImGui::sameLine();

            ImGui::text(gb);

            ImGui::sameLine();

            ImGui::pushStyleColor(ImGui::Color::Text, lblCol);
            ImGui::text("B");
            ImGui::popStyleColor();

            ImGui::sameLine();

            ImGui::text(bb);

            ImGui::sameLine();

            ImGui::pushStyleColor(ImGui::Color::Text, lblCol);
            ImGui::text("A");
            ImGui::popStyleColor();

            ImGui::sameLine();

            ImGui::text(ab);

            sep();

            ImGui::pushStyleColor(ImGui::Color::Text, lblCol);
            ImGui::text("Hex");
            ImGui::popStyleColor();

            ImGui::sameLine();

            ImGui::text(hex);
        }

        float rightStart = ImGui::GetWindowContentRegionMax().x - 400;

        ImGui::sameLine();

        ImGui::SetCursorPosX(std::max(ImGui::GetCursorPosX(), rightStart));

        float const btnSize = ImGui::GetFrameHeight();
        if (ImGui::button("$(layout-centered)", ImVec2(btnSize, 24)))
        {
            frameContent();
        }

        if (ImGui::isItemHovered())
        {
            ImGui::setTooltip("Frame");
        }

        ImGui::sameLine();

        UI::togglePushButton("$(lock)", &keepFramed, ImVec2(btnSize, 24));

        if (ImGui::isItemHovered())
        {
            ImGui::setTooltip("Auto frame");
        }

        ImGui::sameLine();

        ImGui::alignTextToFramePadding();
        ImGui::text("Zoom:");

        ImGui::sameLine();

        if (ImGui::button("$(zoom-out)", ImVec2(btnSize, 0)))
        {
            zoomOut();
        }

        if (ImGui::isItemHovered())
        {
            ImGui::setTooltip("Zoom out");
        }

        ImGui::sameLine();

        ImGui::setNextItemWidth(180);

        if (ImGui::SliderFloat("##zoomslider_sb", &zoomPercent, 5.0f, fillZoomPercentCap, " "))
        {
            presetIndex = 3;
        }

        if (ImGui::isItemHovered())
        {
            ImGui::setTooltip("Adjust zoom");
        }

        ImGui::sameLine();

        if (ImGui::button("$(zoom-in)", ImVec2(btnSize, 0)))
        {
            zoomIn();
        }

        if (ImGui::isItemHovered())
        {
            ImGui::setTooltip("Zoom in");
        }

        char label[64];
        snprintf(label, sizeof(label), "%.1f%%", zoomPercent);

        ImGui::sameLine();

        ImGui::setNextItemWidth(140.0f);
        float const popupH = ImGui::GetTextLineHeightWithSpacing() * 9.0f;

        ImGui::setNextWindowSize(ImVec2(0, popupH), ImGui::Cond::Appearing);

        if (ImGui::beginCombo("##zoomcombo_sb", label))
        {
            static char const* presets[] = {"12.5%", "25%", "50%", "100%", "200%", "400%"};
            float values[] = {12.5f, 25.f, 50.f, 100.f, 200.f, 400.f};

            for (int i = 0; i < 6; ++i)
            {
                bool const isSelected = (zoomPercent == values[i]);
                if (ImGui::selectable(presets[i], isSelected))
                {
                    presetIndex = i;
                    zoomPercent = values[i];
                    resetViewRequested = true;
                }
            }

            ImGui::separator();

            if (ImGui::selectable("Scale to Fit", false))
            {
                pendingZoomAction = PendingZoomAction::Fit;
            }

            if (ImGui::selectable("Scale to Fill", false))
            {
                pendingZoomAction = PendingZoomAction::Fill;
            }

            ImGui::endCombo();
        }

        if (ImGui::isItemHovered())
        {
            ImGui::setTooltip("Zoom presets and commands");
        }

        ImGui::endChild();
    }

    void ImageView::renderMainPanel()
    {
        if (animated)
        {
            ensureAnimatedFrameTextures();
        }
        else
        {
            ensureTexture();
        }

        float drawW = static_cast<float>(textureWidth);
        float drawH = static_cast<float>(textureHeight);

        ImVec2 const availAll = ImGui::getContentSize();
        float const fullW = availAll.x;
        float const contentH = std::max(0.0f, availAll.y);
        float mainW = fullW;

        // Allow ImGui to handle two-finger scroll (trackpad) for panning
        ImGui::WindowFlags childWinFlags = ImGui::WindowFlags::HorizontalScrollbar;
        ImGui::beginChild("ImageScrollRegion", ImVec2(mainW, contentH), ImGui::ChildFlags::None, childWinFlags);

        ImDrawList* dl = ImGui::GetWindowDrawList();

        ImVec2 const childMin = ImGui::GetWindowPos();
        ImVec2 const childMax = ImVec2(childMin.x + ImGui::getContentSize().x, childMin.y + ImGui::getContentSize().y);

        // Background
        {
            if (backgroundMode == BackgroundMode::Transparent)
            {
                // No background
            }
            else if (backgroundMode == BackgroundMode::Checkered)
            {
                ImU32 const c1 = checkerColor1;
                ImU32 const c2 = checkerColor2;
                int const size = std::max(2, checkerSize);

                for (float y = childMin.y; y < childMax.y; y += size)
                {
                    for (float x = childMin.x; x < childMax.x; x += size)
                    {
                        bool const alt = (static_cast<int>((x - childMin.x) / size) + static_cast<int>((y - childMin.y) / size)) % 2 == 0;
                        dl->AddRectFilled(ImVec2(x, y), ImVec2(x + size, y + size), alt ? c1 : c2);
                    }
                }
            }
            else if (backgroundMode == BackgroundMode::Filled)
            {
                dl->AddRectFilled(childMin, childMax, bgFillColor);
            }
            else if (backgroundMode == BackgroundMode::Slashed)
            {
                drawSlashedBackground(dl, childMin, childMax, IM_COL32(255, 255, 255, 255), IM_COL32(180, 180, 180, 255), (float)slashThickness, slashDirection);
            }
        }

        ImVec2 const canvas = ImGui::getContentSize();

        // Compute draw size from manual zoom; update dynamic cap
        drawW = textureWidth * (zoomPercent / 100.0f);
        drawH = textureHeight * (zoomPercent / 100.0f);

        if (textureWidth > 0 && textureHeight > 0)
        {
            float const imageBufferW = static_cast<float>(textureWidth);
            float const imageBufferH = static_cast<float>(textureHeight);

            float scaleX = (imageBufferW > 0.0f) ? (canvas.x / imageBufferW) : 1.0f;
            float scaleY = (imageBufferH > 0.0f) ? (canvas.y / imageBufferH) : 1.0f;
            float const fillScale = std::max(scaleX, scaleY);

            if (canvas.x >= 64.0f && canvas.y >= 64.0f)
            {
                fillZoomPercentCap = std::max(5.0f, fillScale * 100.0f);
            }

            if (pendingZoomAction != PendingZoomAction::None && isSized && defaultZoomDelayFrames <= 0)
            {
                float scale = 1.0f;
                if (pendingZoomAction == PendingZoomAction::Fit)
                {
                    scale = std::min(scaleX, scaleY);
                }
                else
                {
                    scale = std::max(scaleX, scaleY);
                    ImGuiStyle const& s = ImGui::getStyle();
                    float const sb = s.ScrollbarSize;

                    float availW = canvas.x;
                    float availH = canvas.y;

                    for (int i = 0; i < 2; ++i)
                    {
                        float testW = imageBufferW * scale;
                        float testH = imageBufferH * scale;

                        bool needsV = testH > availH;
                        bool needsH = testW > availW;

                        if (needsV && !needsH)
                        {
                            float const newAvailW = std::max(0.0f, availW - sb);
                            scale = std::max(newAvailW / imageBufferW, availH / imageBufferH);
                        }
                        else if (needsH && !needsV)
                        {
                            float const newAvailH = std::max(0.0f, availH - sb);
                            scale = std::max(availW / imageBufferW, newAvailH / imageBufferH);
                        }
                        else
                        {
                            break;
                        }
                    }
                }

                float const candidateZoom = scale * 100.0f;

                zoomPercent = std::clamp(candidateZoom, 5.0f, fillZoomPercentCap);
                drawW = textureWidth * (zoomPercent / 100.0f);
                drawH = textureHeight * (zoomPercent / 100.0f);

                float const centerScrollX = std::max(0.0f, (drawW - canvas.x) * 0.5f);
                float const centerScrollY = std::max(0.0f, (drawH - canvas.y) * 0.5f);

                ImGui::SetScrollX(centerScrollX);
                ImGui::SetScrollY(centerScrollY);

                manualPanOffset = ImVec2(0.0f, 0.0f);
                pendingZoomAction = PendingZoomAction::None;
            }
        }

        // No slider sync in manual-only mode

        ImVec2 const start = ImGui::GetCursorScreenPos();

        ImVec2 pos = start;
        if (drawW < canvas.x)
        {
            float baseX = start.x + (canvas.x - drawW) * 0.5f;
            float minX = start.x;
            float maxX = start.x + canvas.x - drawW;
            float desiredX = baseX + manualPanOffset.x;

            if (desiredX < minX)
            {
                desiredX = minX;
            }

            if (desiredX > maxX)
            {
                desiredX = maxX;
            }

            manualPanOffset.x = desiredX - baseX;
            pos.x = desiredX;
        }
        else
        {
            pos.x = start.x;
        }

        if (drawH < canvas.y)
        {
            float baseY = start.y + (canvas.y - drawH) * 0.5f;
            float minY = start.y;
            float maxY = start.y + canvas.y - drawH;
            float desiredY = baseY + manualPanOffset.y;

            if (desiredY < minY)
            {
                desiredY = minY;
            }

            if (desiredY > maxY)
            {
                desiredY = maxY;
            }

            manualPanOffset.y = desiredY - baseY;
            pos.y = desiredY;
        }
        else
        {
            pos.y = start.y;
        }

        {
            ImGuiIO const& io = ImGui::GetIO();

            // Reset view after preset
            if (resetViewRequested)
            {
                ImGui::SetScrollX(0.0f);
                ImGui::SetScrollY(0.0f);

                resetViewRequested = false;
                manualPanOffset = ImVec2(0.0f, 0.0f);
            }

            {
                float wheel = 0.0f;
                if (io.KeyCtrl)
                {
                    wheel = io.MouseWheel;

                    if (wheel == 0.0f && std::abs(io.MouseWheelH) > 0.0f)
                    {
                        wheel = io.MouseWheelH;
                    }
                }

                if (ImGui::isWindowHovered(ImGui::HoveredFlags::ChildWindows) && wheel != 0.0f)
                {
                    float const oldZoom = zoomPercent;
                    zoomPercent *= (wheel > 0.0f) ? 1.1f : 0.9f;
                    zoomPercent = std::clamp(zoomPercent, 5.0f, fillZoomPercentCap);

                    ImVec2 const mouse = io.MousePos;

                    float const imageBufferX = (mouse.x - pos.x + ImGui::GetScrollX()) / (oldZoom / 100.0f);
                    float const imageBufferY = (mouse.y - pos.y + ImGui::GetScrollY()) / (oldZoom / 100.0f);
                    float const newScale = (zoomPercent / 100.0f);

                    ImGui::SetScrollX(imageBufferX * newScale - (mouse.x - pos.x));
                    ImGui::SetScrollY(imageBufferY * newScale - (mouse.y - pos.y));
                }

                // Mouse panning: middle button or Shift+Left drag
                if (ImGui::isWindowHovered(ImGui::HoveredFlags::ChildWindows))
                {
                    bool const dragPan = ImGui::isMouseDragging(ImGui::MouseButton::Left) && io.KeyShift;

                    if (dragPan)
                    {
                        if (drawW <= canvas.x)
                        {
                            float baseX = start.x + (canvas.x - drawW) * 0.5f;
                            float minX = start.x;
                            float maxX = start.x + canvas.x - drawW;
                            float desiredX = baseX + manualPanOffset.x + io.MouseDelta.x;

                            if (desiredX < minX)
                            {
                                desiredX = minX;
                            }

                            if (desiredX > maxX)
                            {
                                desiredX = maxX;
                            }

                            manualPanOffset.x = desiredX - baseX;
                        }
                        else
                        {
                            ImGui::SetScrollX(ImGui::GetScrollX() - io.MouseDelta.x);
                        }

                        if (drawH <= canvas.y)
                        {
                            float baseY = start.y + (canvas.y - drawH) * 0.5f;
                            float minY = start.y;
                            float maxY = start.y + canvas.y - drawH;
                            float desiredY = baseY + manualPanOffset.y + io.MouseDelta.y;

                            if (desiredY < minY)
                            {
                                desiredY = minY;
                            }

                            if (desiredY > maxY)
                            {
                                desiredY = maxY;
                            }

                            manualPanOffset.y = desiredY - baseY;
                        }
                        else
                        {
                            ImGui::SetScrollY(ImGui::GetScrollY() - io.MouseDelta.y);
                        }
                    }
                    else
                    {
                        bool const dragScrollPan = ImGui::isMouseDragging(ImGui::MouseButton::Left);
                        if (dragScrollPan)
                        {
                            ImGui::SetScrollX(ImGui::GetScrollX() - io.MouseDelta.x);
                            ImGui::SetScrollY(ImGui::GetScrollY() - io.MouseDelta.y);
                        }
                    }
                }
            }
        }

        ImVec2 drawPos = pos;
        ImGui::setCursorScreenPos(drawPos);

        auto drawOnionFrame = [&](usize frameIndex, ImU32 tintColor)
        {
            if (frameIndex >= animatedFrameTextures.getCount())
            {
                return;
            }

            GLuint baseTex = animatedFrameTextures[frameIndex];

            if (baseTex == 0)
            {
                return;
            }

            float alpha = std::clamp(onionOpacity / 100.0f, 0.0f, 1.0f);
            ImU32 color;
            if (onionMode == OnionMode::Merge)
            {
                color = IM_COL32(255, 255, 255, (int)std::round(alpha * 255.0f));
            }
            else
            {
                int r = (tintColor >> IM_COL32_R_SHIFT) & 0xFF;
                int g = (tintColor >> IM_COL32_G_SHIFT) & 0xFF;
                int b = (tintColor >> IM_COL32_B_SHIFT) & 0xFF;
                int a = (int)std::round(alpha * 255.0f);
                color = IM_COL32(r, g, b, a);
            }

            ImVec2 pmin = drawPos;
            ImVec2 pmax = ImVec2(drawPos.x + drawW, drawPos.y + drawH);
            dl->AddImage((ImTextureID)(intptr_t)baseTex, pmin, pmax, ImVec2(0, 0), ImVec2(1, 1), color);
        };

        // Determine which texture to use
        GLuint renderTextureId = glTextureId;

        if (animated && currentFrame < animatedFrameTextures.getCount())
        {
            GLuint frameTexture = animatedFrameTextures[currentFrame];
            if (frameTexture != 0)
            {
                renderTextureId = frameTexture;
            }
        }

        if (renderTextureId == 0)
        {
            ImGui::dummy(ImVec2(drawW, drawH));
            ImGui::endChild();
            return;
        }

        bool drawBackOnion = hasFrameTiming && onionEnabled && onionLayer == OnionLayer::Back && image.frames.getCount() > 1;
        bool drawFrontOnion = hasFrameTiming && onionEnabled && onionLayer == OnionLayer::Front && image.frames.getCount() > 1;

        if (drawBackOnion)
        {
            ImGui::setCursorScreenPos(drawPos);

            bool hasPrevious = currentFrame > 0 || loop;
            bool hasNext = (currentFrame + 1) < image.frames.getCount() || loop;

            usize prevIndex = hasPrevious ? ((currentFrame == 0) ? (image.frames.getCount() - 1) : (currentFrame - 1)) : currentFrame;
            usize nextIndex = hasNext ? ((currentFrame + 1 >= image.frames.getCount()) ? 0 : (currentFrame + 1)) : currentFrame;

            ImU32 prevColor = IM_COL32((int)std::round(onionPrevColor.x * 255.0f), (int)std::round(onionPrevColor.y * 255.0f), (int)std::round(onionPrevColor.z * 255.0f), 255);
            ImU32 nextColor = IM_COL32((int)std::round(onionNextColor.x * 255.0f), (int)std::round(onionNextColor.y * 255.0f), (int)std::round(onionNextColor.z * 255.0f), 255);

            if (hasPrevious)
            {
                drawOnionFrame(prevIndex, prevColor);
            }

            ImGui::setCursorScreenPos(drawPos);

            if (hasNext)
            {
                drawOnionFrame(nextIndex, nextColor);
            }

            ImGui::setCursorScreenPos(drawPos);
        }

        if (showR && showG && showB && showA)
        {
            ImGui::Image(reinterpret_cast<void*>(static_cast<intptr_t>(renderTextureId)), ImVec2(drawW, drawH));
        }
        else
        {
            ensureMaskResources();
            renderMaskPass();

            GLuint maskedRenderTextureId = renderTextureId;
            if (animated && currentFrame < maskedAnimatedFrameTextures.getCount())
            {
                GLuint maskedFrameTexture = maskedAnimatedFrameTextures[currentFrame];
                if (maskedFrameTexture != 0)
                {
                    maskedRenderTextureId = maskedFrameTexture;
                }
            }
            else if (maskedTextureId != 0)
            {
                maskedRenderTextureId = maskedTextureId;
            }

            ImGui::Image(reinterpret_cast<void*>(static_cast<intptr_t>(maskedRenderTextureId)), ImVec2(drawW, drawH));
        }

        if (drawFrontOnion)
        {
            ImGui::setCursorScreenPos(drawPos);

            bool hasPrevious = currentFrame > 0 || loop;
            bool hasNext = (currentFrame + 1) < image.frames.getCount() || loop;

            usize prevIndex = hasPrevious ? ((currentFrame == 0) ? (image.frames.getCount() - 1) : (currentFrame - 1)) : currentFrame;
            usize nextIndex = hasNext ? ((currentFrame + 1 >= image.frames.getCount()) ? 0 : (currentFrame + 1)) : currentFrame;
            ImU32 prevColor = IM_COL32((int)std::round(onionPrevColor.x * 255.0f), (int)std::round(onionPrevColor.y * 255.0f), (int)std::round(onionPrevColor.z * 255.0f), 255);
            ImU32 nextColor = IM_COL32((int)std::round(onionNextColor.x * 255.0f), (int)std::round(onionNextColor.y * 255.0f), (int)std::round(onionNextColor.z * 255.0f), 255);

            if (hasPrevious)
            {
                drawOnionFrame(prevIndex, prevColor);
            }

            ImGui::setCursorScreenPos(drawPos);

            if (hasNext)
            {
                drawOnionFrame(nextIndex, nextColor);
            }

            ImGui::setCursorScreenPos(drawPos);
        }

        // Update mouse pixel coordinate for status bar
        mouseOverImage = false;
        mousePixelX = mousePixelY = -1;
        ImVec2 const mouse = ImGui::GetIO().MousePos;

        if (mouse.x >= drawPos.x && mouse.x < drawPos.x + drawW && mouse.y >= drawPos.y && mouse.y < drawPos.y + drawH)
        {
            mouseOverImage = true;
            float const scaleX = drawW / static_cast<float>(textureWidth);
            float const scaleY = drawH / static_cast<float>(textureHeight);
            float const px = (mouse.x - drawPos.x) / scaleX;
            float const py = (mouse.y - drawPos.y) / scaleY;

            mousePixelX = std::clamp(static_cast<int>(px), 0, textureWidth - 1);
            mousePixelY = std::clamp(static_cast<int>(py), 0, textureHeight - 1);
        }

        // Handle pick mode interactions (click to select pixel, Esc or outside-click to cancel)
        if (inspectorPickMode)
        {
            if (ImGui::IsKeyPressed(ImGuiKey_Escape))
            {
                inspectorPickMode = false;
            }
            else if (ImGui::isMouseClicked(ImGui::MouseButton::Left))
            {
                if (mouseOverImage)
                {
                    inspectorX = mousePixelX;
                    inspectorY = mousePixelY;
                    inspectorPickMode = false;
                }
                else if (!inspectorJustActivated)
                {
                    inspectorPickMode = false;
                }
            }

            inspectorJustActivated = false;
        }

        // Optional pixel grid overlay, aligned to image pixels (after drawing the image)
        if (showGrid && gridStep > 0)
        {
            float const scaleX = drawW / static_cast<float>(textureWidth);
            float const scaleY = drawH / static_cast<float>(textureHeight);

            // Only draw grid when at least one screen pixel per image pixel for crisp alignment
            if (scaleX >= 1.0f && scaleY >= 1.0f)
            {
                ImU32 gridCol = gridColor;
                int const stepPx = std::max(1, gridStep);

                // Vertical lines at image pixel multiples
                for (int ix = 0; ix <= textureWidth; ix += stepPx)
                {
                    float x = drawPos.x + ix * scaleX;
                    x = std::floor(x) + 0.5f; // snap to pixel center for sharp 1px line
                    dl->AddLine(ImVec2(x, drawPos.y), ImVec2(x, drawPos.y + drawH), gridCol, gridThickness);
                }

                // Horizontal lines
                for (int iy = 0; iy <= textureHeight; iy += stepPx)
                {
                    float y = drawPos.y + iy * scaleY;
                    y = std::floor(y) + 0.5f;
                    dl->AddLine(ImVec2(drawPos.x, y), ImVec2(drawPos.x + drawW, y), gridCol, gridThickness);
                }
            }
        }

        if (showNavigator && textureWidth > 0 && textureHeight > 0)
        {
            ImDrawList* overlayDrawList = ImGui::GetWindowDrawList();

            ImVec2 const childMin2 = ImGui::GetWindowPos();
            ImVec2 const childMax2 = ImVec2(childMin2.x + canvas.x, childMin2.y + canvas.y);

            float const thumbMaxW = 220.0f;
            float const thumbMaxH = 160.0f;
            float const thumbScale = std::min(thumbMaxW / static_cast<float>(textureWidth), thumbMaxH / static_cast<float>(textureHeight));

            float const thumbW = std::max(1.0f, static_cast<float>(textureWidth) * thumbScale);
            float const thumbH = std::max(1.0f, static_cast<float>(textureHeight) * thumbScale);

            float const overlayY = (navigatorPosition == NavigatorPosition::Top)
                                     ? (childMin2.y + 12.0f)
                                     : (childMax2.y - thumbH - 12.0f);
            ImVec2 const overlayPos = ImVec2(childMax2.x - thumbW - 12.0f, overlayY);
            ImVec2 const overlayMin = overlayPos;
            ImVec2 const overlayMax = ImVec2(overlayPos.x + thumbW, overlayPos.y + thumbH);

            GLuint navigatorTextureId = glTextureId;
            if (animated && currentFrame < animatedFrameTextures.getCount())
            {
                GLuint frameTexture = animatedFrameTextures[currentFrame];
                if (frameTexture != 0)
                {
                    navigatorTextureId = frameTexture;
                }
            }

            overlayDrawList->AddRectFilled(overlayMin, overlayMax, IM_COL32(20, 20, 20, 140), 4.0f);
            overlayDrawList->AddImage(reinterpret_cast<void*>(static_cast<intptr_t>(navigatorTextureId)), overlayMin, overlayMax);
            overlayDrawList->AddRect(overlayMin, overlayMax, IM_COL32(180, 180, 180, 200), 4.0f);

            float const imageBufferScaleX = drawW / static_cast<float>(textureWidth);
            float const imageBufferScaleY = drawH / static_cast<float>(textureHeight);
            float const imageBufferViewW = std::min(static_cast<float>(textureWidth), canvas.x / imageBufferScaleX);
            float const imageBufferViewH = std::min(static_cast<float>(textureHeight), canvas.y / imageBufferScaleY);
            float const imageBufferTopLeftX = (drawW > canvas.x) ? (ImGui::GetScrollX() / imageBufferScaleX) : 0.0f;
            float const imageBufferTopLeftY = (drawH > canvas.y) ? (ImGui::GetScrollY() / imageBufferScaleY) : 0.0f;
            float const thumbScaleX = thumbW / static_cast<float>(textureWidth);
            float const thumbScaleY = thumbH / static_cast<float>(textureHeight);

            ImVec2 const viewMin = ImVec2(overlayMin.x + imageBufferTopLeftX * thumbScaleX,
                                          overlayMin.y + imageBufferTopLeftY * thumbScaleY);
            ImVec2 const viewMax = ImVec2(viewMin.x + imageBufferViewW * thumbScaleX,
                                          viewMin.y + imageBufferViewH * thumbScaleY);
            overlayDrawList->AddRect(viewMin, viewMax, IM_COL32(220, 50, 50, 255), 2.0f);

            ImVec2 const mouse = ImGui::GetIO().MousePos;
            bool const mouseInOverlay = mouse.x >= overlayMin.x && mouse.x <= overlayMax.x && mouse.y >= overlayMin.y && mouse.y <= overlayMax.y;
            bool const mouseOnRect = mouse.x >= viewMin.x && mouse.x <= viewMax.x && mouse.y >= viewMin.y && mouse.y <= viewMax.y;

            if (mouseInOverlay)
            {
                ImGui::setMouseCursor(ImGui::MouseCursor::Hand);
            }

            if (mouseInOverlay && ImGui::isMouseDown(ImGui::MouseButton::Left))
            {
                float mx = std::clamp(mouse.x, overlayMin.x, overlayMax.x);
                float my = std::clamp(mouse.y, overlayMin.y, overlayMax.y);

                float imageBufferCenterX = (mx - overlayMin.x) / thumbScaleX;
                float imageBufferCenterY = (my - overlayMin.y) / thumbScaleY;

                float newTopLeftX = imageBufferCenterX - imageBufferViewW * 0.5f;
                float newTopLeftY = imageBufferCenterY - imageBufferViewH * 0.5f;
                newTopLeftX = std::clamp(newTopLeftX, 0.0f, std::max(0.0f, static_cast<float>(textureWidth) - imageBufferViewW));
                newTopLeftY = std::clamp(newTopLeftY, 0.0f, std::max(0.0f, static_cast<float>(textureHeight) - imageBufferViewH));

                if (drawW > canvas.x)
                {
                    ImGui::SetScrollX(newTopLeftX * imageBufferScaleX);
                }

                if (drawH > canvas.y)
                {
                    ImGui::SetScrollY(newTopLeftY * imageBufferScaleY);
                }
            }
        }

        isSized = true;
        if (defaultZoomDelayFrames > 0)
        {
            defaultZoomDelayFrames--;
        }
        ImGui::endChild();
    }

    void ImageView::computeHistograms()
    {
        if (!histogramNeedsUpdate)
        {
            return;
        }

        if (!loaded || imageBuffer.width <= 0 || imageBuffer.height <= 0)
        {
            lumaHistogram.fillWith(0.0f);
            rHistogram.fillWith(0.0f);
            gHistogram.fillWith(0.0f);
            bHistogram.fillWith(0.0f);
            histogramNeedsUpdate = false;
            return;
        }

        lumaHistogram.fillWith(0.0f);
        rHistogram.fillWith(0.0f);
        gHistogram.fillWith(0.0f);
        bHistogram.fillWith(0.0f);

        Data::PixelFormat format;
        Vector<uint8> pixels = getFramePixels(currentFrame, format);

        if (format != Data::PixelFormat::RGBA8)
        {
            uint8 const* palettePtr = imageBuffer.palette.hasValue() ? imageBuffer.palette.getValue().asPointer() : nullptr;
            pixels = Graphics::ImageConversions::convertPixelFormat(
                pixels.asPointer(), imageBuffer.width * static_cast<int>(Data::ImageBuffer{.format = format}.getBytesPerPixel()), palettePtr, imageBuffer.width, imageBuffer.height, format, Data::PixelFormat::RGBA8);
        }

        usize const count = static_cast<usize>(imageBuffer.width * imageBuffer.height);

        for (usize i = 0; i < count; ++i)
        {
            uint8 r = pixels[i * 4 + 0];
            uint8 g = pixels[i * 4 + 1];
            uint8 b = pixels[i * 4 + 2];
            rHistogram[(usize)r] += 1.0f;
            gHistogram[(usize)g] += 1.0f;
            bHistogram[(usize)b] += 1.0f;
            float y = 0.2126f * (r / 255.0f) + 0.7152f * (g / 255.0f) + 0.0722f * (b / 255.0f);
            int bin = std::clamp(static_cast<int>(y * 255.0f + 0.5f), 0, 255);
            lumaHistogram[(usize)bin] += 1.0f;
        }

        histogramNeedsUpdate = false;
    }

    void ImageView::renderOptionsMenu()
    {
        SettingsService* settingsService = MOSAIC_SERVICE(ViewSettingsService) ? MOSAIC_SERVICE(ViewSettingsService)->getStore() : nullptr;
        UI::ViewSettings vs(settingsService, String("ui/views/") + getId() + "/");

        ImGui::text("Background");
        ImGui::separator();
        ImGui::setNextItemWidth(160);

        char const* bgLabel = (backgroundMode == BackgroundMode::Transparent)
                                ? "Transparent"
                                : (backgroundMode == BackgroundMode::Filled ? "Filled"
                                                                            : (backgroundMode == BackgroundMode::Checkered ? "Checkered" : "Slashed"));

        if (ImGui::beginCombo("Mode", bgLabel))
        {
            bool selT = backgroundMode == BackgroundMode::Transparent;
            if (ImGui::selectable("Transparent", selT))
            {
                backgroundMode = BackgroundMode::Transparent;
                vs.set("options/backgroundMode", (int)backgroundMode);
            }

            bool selF = backgroundMode == BackgroundMode::Filled;
            if (ImGui::selectable("Filled", selF))
            {
                backgroundMode = BackgroundMode::Filled;
                vs.set("options/backgroundMode", (int)backgroundMode);
            }

            bool selC = backgroundMode == BackgroundMode::Checkered;
            if (ImGui::selectable("Checkered", selC))
            {
                backgroundMode = BackgroundMode::Checkered;
                vs.set("options/backgroundMode", (int)backgroundMode);
            }

            bool selS = backgroundMode == BackgroundMode::Slashed;
            if (ImGui::selectable("Slashed", selS))
            {
                backgroundMode = BackgroundMode::Slashed;
                vs.set("options/backgroundMode", (int)backgroundMode);
            }

            ImGui::endCombo();
        }

        if (backgroundMode == BackgroundMode::Filled)
        {
            float c[4] = {((bgFillColor >> IM_COL32_R_SHIFT) & 0xFF) / 255.0f, ((bgFillColor >> IM_COL32_G_SHIFT) & 0xFF) / 255.0f, ((bgFillColor >> IM_COL32_B_SHIFT) & 0xFF) / 255.0f, ((bgFillColor >> IM_COL32_A_SHIFT) & 0xFF) / 255.0f};

            if (ImGui::colorEdit4("Fill Color", c, ImGui::ColorEditFlags::NoInputs))
            {
                bgFillColor = IM_COL32((int)(c[0] * 255.0f), (int)(c[1] * 255.0f), (int)(c[2] * 255.0f), (int)(c[3] * 255.0f));
                vs.set("options/bgFillColor", (int)bgFillColor);
            }
        }
        else if (backgroundMode == BackgroundMode::Checkered)
        {
            ImGui::setNextItemWidth(160);
            if (ImGui::SliderInt("Checker Size", &checkerSize, 4, 32))
            {
                vs.set("options/checkerSize", checkerSize);
            }

            float c1[4] = {((checkerColor1 >> IM_COL32_R_SHIFT) & 0xFF) / 255.0f, ((checkerColor1 >> IM_COL32_G_SHIFT) & 0xFF) / 255.0f, ((checkerColor1 >> IM_COL32_B_SHIFT) & 0xFF) / 255.0f, ((checkerColor1 >> IM_COL32_A_SHIFT) & 0xFF) / 255.0f};
            if (ImGui::colorEdit4("Checker Color 1", c1, ImGui::ColorEditFlags::NoInputs))
            {
                checkerColor1 = IM_COL32((int)(c1[0] * 255.0f), (int)(c1[1] * 255.0f), (int)(c1[2] * 255.0f), (int)(c1[3] * 255.0f));
                vs.set("options/checkerColor1", (int)checkerColor1);
            }

            float c2[4] = {((checkerColor2 >> IM_COL32_R_SHIFT) & 0xFF) / 255.0f, ((checkerColor2 >> IM_COL32_G_SHIFT) & 0xFF) / 255.0f, ((checkerColor2 >> IM_COL32_B_SHIFT) & 0xFF) / 255.0f, ((checkerColor2 >> IM_COL32_A_SHIFT) & 0xFF) / 255.0f};
            if (ImGui::colorEdit4("Checker Color 2", c2, ImGui::ColorEditFlags::NoInputs))
            {
                checkerColor2 = IM_COL32((int)(c2[0] * 255.0f), (int)(c2[1] * 255.0f), (int)(c2[2] * 255.0f), (int)(c2[3] * 255.0f));
                vs.set("options/checkerColor2", (int)checkerColor2);
            }
        }
        else if (backgroundMode == BackgroundMode::Slashed)
        {
            ImGui::setNextItemWidth(160);

            char const* dirLabel = slashDirection == SlashDirection::Forward ? "Forward" : "Backward";

            if (ImGui::beginCombo("Direction", dirLabel))
            {
                bool selF = slashDirection == SlashDirection::Forward;
                if (ImGui::selectable("Forward", selF))
                {
                    slashDirection = SlashDirection::Forward;
                    vs.set("options/slashDirection", (int)slashDirection);
                }

                bool selB = slashDirection == SlashDirection::Backward;
                if (ImGui::selectable("Backward", selB))
                {
                    slashDirection = SlashDirection::Backward;
                    vs.set("options/slashDirection", (int)slashDirection);
                }

                ImGui::endCombo();
            }

            ImGui::setNextItemWidth(160);

            if (ImGui::SliderInt("Thickness", &slashThickness, 1, 48))
            {
                vs.set("options/slashThickness", slashThickness);
            }
        }

        ImGui::separator();
        ImGui::text("Grid");

        if (ImGui::checkbox("Show Pixel Grid", &showGrid))
        {
            vs.set("options/showGrid", showGrid);
        }

        if (ImGui::isItemHovered())
        {
            ImGui::setTooltip("Overlay a grid aligned to image pixels");
        }

        if (showGrid)
        {
            ImGui::setNextItemWidth(160);

            if (ImGui::SliderInt("Grid Step", &gridStep, 1, 16))
            {
                vs.set("options/gridStep", gridStep);
            }

            if (ImGui::isItemHovered())
            {
                ImGui::setTooltip("Draw grid line every N pixels");
            }

            float col[4] = {((gridColor >> IM_COL32_R_SHIFT) & 0xFF) / 255.0f, ((gridColor >> IM_COL32_G_SHIFT) & 0xFF) / 255.0f, ((gridColor >> IM_COL32_B_SHIFT) & 0xFF) / 255.0f, ((gridColor >> IM_COL32_A_SHIFT) & 0xFF) / 255.0f};
            if (ImGui::colorEdit4("Grid Color", col, ImGui::ColorEditFlags::NoInputs))
            {
                gridColor = IM_COL32((int)(col[0] * 255.0f), (int)(col[1] * 255.0f), (int)(col[2] * 255.0f), (int)(col[3] * 255.0f));
                vs.set("options/gridColor", (int)gridColor);
            }

            ImGui::setNextItemWidth(160);

            if (ImGui::SliderFloat("Grid Thickness", &gridThickness, 0.5f, 3.0f, "%.1f"))
            {
                vs.set("options/gridThickness", gridThickness);
            }
        }

        ImGui::separator();
        ImGui::text("Navigator");

        if (ImGui::checkbox("Show Navigator", &showNavigator))
        {
            vs.set("navigator/show", showNavigator);
        }

        char const* navPosLabel = (navigatorPosition == NavigatorPosition::Top) ? "Top" : "Bottom";
        if (ImGui::beginCombo("Position", navPosLabel))
        {
            bool selTop = navigatorPosition == NavigatorPosition::Top;
            if (ImGui::selectable("Top", selTop))
            {
                navigatorPosition = NavigatorPosition::Top;
                vs.set("navigator/position", (int)navigatorPosition);
            }

            bool selBottom = navigatorPosition == NavigatorPosition::Bottom;
            if (ImGui::selectable("Bottom", selBottom))
            {
                navigatorPosition = NavigatorPosition::Bottom;
                vs.set("navigator/position", (int)navigatorPosition);
            }

            ImGui::endCombo();
        }
    }

    void ImageView::renderHistogramPanel()
    {
        if (UI::Toolbar::begin("HistogramToolBar"))
        {
            ImGui::alignTextToFramePadding();

            ImGui::text("Mode:");

            ImGui::sameLine();

            char const* modeLabel = "";
            switch (histogramMode)
            {
                case HistogramMode::Luminance:
                    modeLabel = "Luminance";
                    break;
                case HistogramMode::RGB:
                    modeLabel = "RGB";
                    break;
                case HistogramMode::RGBAndLuminance:
                    modeLabel = "RGB+Luminance";
                    break;
                case HistogramMode::Red:
                    modeLabel = "Red";
                    break;
                case HistogramMode::Green:
                    modeLabel = "Green";
                    break;
                case HistogramMode::Blue:
                    modeLabel = "Blue";
                    break;
            }

            ImGui::setNextItemWidth(180);

            if (ImGui::beginCombo("##histo_mode", modeLabel))
            {
                bool sel = histogramMode == HistogramMode::Luminance;
                if (ImGui::selectable("Luminance", sel))
                    histogramMode = HistogramMode::Luminance;
                sel = histogramMode == HistogramMode::RGB;
                if (ImGui::selectable("RGB", sel))
                    histogramMode = HistogramMode::RGB;
                sel = histogramMode == HistogramMode::RGBAndLuminance;
                if (ImGui::selectable("RGB+Luminance", sel))
                    histogramMode = HistogramMode::RGBAndLuminance;
                sel = histogramMode == HistogramMode::Red;
                if (ImGui::selectable("Red", sel))
                    histogramMode = HistogramMode::Red;
                sel = histogramMode == HistogramMode::Green;
                if (ImGui::selectable("Green", sel))
                    histogramMode = HistogramMode::Green;
                sel = histogramMode == HistogramMode::Blue;
                if (ImGui::selectable("Blue", sel))
                    histogramMode = HistogramMode::Blue;
                ImGui::endCombo();
            }

            UI::renderVerticalSeparator();

            ImGui::sameLine();

            ImGui::text("Background:");

            ImGui::sameLine();

            char const* bgLabel = "";
            switch (histogramBackground)
            {
                case HistogramBackground::Dark:
                    bgLabel = "Dark";
                    break;

                case HistogramBackground::Light:
                    bgLabel = "Light";
                    break;

                case HistogramBackground::Transparent:
                    bgLabel = "Transparent";
                    break;
            }

            ImGui::setNextItemWidth(160);

            if (ImGui::beginCombo("##histo_bg", bgLabel))
            {
                bool sel2 = histogramBackground == HistogramBackground::Dark;
                if (ImGui::selectable("Dark background", sel2))
                {
                    histogramBackground = HistogramBackground::Dark;
                }

                sel2 = histogramBackground == HistogramBackground::Light;
                if (ImGui::selectable("Light background", sel2))
                {
                    histogramBackground = HistogramBackground::Light;
                }

                sel2 = histogramBackground == HistogramBackground::Transparent;
                if (ImGui::selectable("Transparent", sel2))
                {
                    histogramBackground = HistogramBackground::Transparent;
                }
                ImGui::endCombo();
            }

            UI::Toolbar::end();
        }

        computeHistograms();

        ImVec2 const sz = ImGui::getContentSize();
        float const w = std::max(1.0f, sz.x - 8.0f);
        float const h = std::max(1.0f, sz.y - 8.0f);
        ImDrawList* dl2 = ImGui::GetWindowDrawList();
        ImVec2 p0 = ImGui::GetCursorScreenPos();
        ImVec2 p1 = ImVec2(p0.x + w, p0.y + h);

        if (histogramBackground == HistogramBackground::Dark)
        {
            dl2->AddRectFilled(p0, p1, IM_COL32(20, 20, 20, 255));
        }
        else if (histogramBackground == HistogramBackground::Light)
        {
            dl2->AddRectFilled(p0, p1, IM_COL32(235, 235, 235, 255));
        }

        // Transparent: do not redraw any background; keep dock panel background
        dl2->AddRect(p0, p1, IM_COL32(80, 80, 80, 255));

        float maxV = 1.0f;
        auto updateMax = [&maxV](Array<float, 256> const& a)
        {
            for (float v : a)
            {
                if (v > maxV)
                    maxV = v;
            }
        };

        switch (histogramMode)
        {
            case HistogramMode::Luminance:
                updateMax(lumaHistogram);
                break;

            case HistogramMode::RGB:
                updateMax(rHistogram);
                updateMax(gHistogram);
                updateMax(bHistogram);
                break;

            case HistogramMode::RGBAndLuminance:
                updateMax(lumaHistogram);
                updateMax(rHistogram);
                updateMax(gHistogram);
                updateMax(bHistogram);
                break;

            case HistogramMode::Red:
                updateMax(rHistogram);
                break;

            case HistogramMode::Green:
                updateMax(gHistogram);
                break;

            case HistogramMode::Blue:
                updateMax(bHistogram);
                break;
        }

        float barW = w / 256.0f;
        auto drawBars = [&](Array<float, 256> const& a, ImU32 col)
        {
            for (int i = 0; i < 256; ++i)
            {
                float v = a[(usize)i] / (maxV > 0.0f ? maxV : 1.0f);
                float x0 = p0.x + i * barW;
                float x1 = x0 + std::max(1.0f, barW);
                float y1 = p1.y;
                float y0 = p1.y - v * (h - 2.0f);
                dl2->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), col);
            }
        };

        if (histogramMode == HistogramMode::Luminance)
        {
            drawBars(lumaHistogram, IM_COL32(230, 230, 230, 220));
        }
        else if (histogramMode == HistogramMode::RGB)
        {
            drawBars(rHistogram, IM_COL32(255, 80, 80, 160));
            drawBars(gHistogram, IM_COL32(80, 255, 80, 160));
            drawBars(bHistogram, IM_COL32(80, 160, 255, 160));
        }
        else if (histogramMode == HistogramMode::RGBAndLuminance)
        {
            drawBars(lumaHistogram, IM_COL32(230, 230, 230, 200));
            drawBars(rHistogram, IM_COL32(255, 80, 80, 140));
            drawBars(gHistogram, IM_COL32(80, 255, 80, 140));
            drawBars(bHistogram, IM_COL32(80, 160, 255, 140));
        }
        else if (histogramMode == HistogramMode::Red)
        {
            drawBars(rHistogram, IM_COL32(255, 80, 80, 200));
        }
        else if (histogramMode == HistogramMode::Green)
        {
            drawBars(gHistogram, IM_COL32(80, 255, 80, 200));
        }
        else if (histogramMode == HistogramMode::Blue)
        {
            drawBars(bHistogram, IM_COL32(80, 160, 255, 200));
        }

        ImGui::dummy(ImVec2(w, h));
    }

    void ImageView::registerViewSettings(UI::ViewSettings& settings)
    {
        settings.registerKey<int>("options/backgroundMode", (int)BackgroundMode::Checkered);
        settings.registerKey<int>("options/checkerSize", 8);
        settings.registerKey<int>("options/slashDirection", (int)SlashDirection::Forward);
        settings.registerKey<int>("options/slashThickness", 12);
        settings.registerKey<int>("frames/thumbSize", 96);
        settings.registerKey<bool>("view/keepFramed", false);
        settings.registerKey<bool>("options/showGrid", false);
        settings.registerKey<int>("options/gridStep", 1);
        settings.registerKey<int>("options/gridColor", (int)IM_COL32(0, 0, 0, 48));
        settings.registerKey<float>("options/gridThickness", 1.0f);
        settings.registerKey<int>("options/checkerColor1", (int)IM_COL32(200, 200, 200, 255));
        settings.registerKey<int>("options/checkerColor2", (int)IM_COL32(150, 150, 150, 255));
        settings.registerKey<int>("options/bgFillColor", (int)IM_COL32(235, 235, 235, 255));
        settings.registerKey<int>("histogram/mode", (int)HistogramMode::RGB);
        settings.registerKey<int>("histogram/background", (int)HistogramBackground::Transparent);
        settings.registerKey<bool>("navigator/show", true);
        settings.registerKey<int>("navigator/position", (int)NavigatorPosition::Top);
        settings.registerKey<int>("inspector/radius", 5);
    }

    void ImageView::saveViewState(UI::ViewSettings const& settings) const
    {
        settings.set("options/backgroundMode", (int)backgroundMode);
        settings.set("options/checkerSize", checkerSize);
        settings.set("options/slashDirection", (int)slashDirection);
        settings.set("options/slashThickness", slashThickness);
        settings.set("frames/thumbSize", framesThumbSize);
        settings.set("view/keepFramed", keepFramed);
        settings.set("options/showGrid", showGrid);
        settings.set("options/gridStep", gridStep);
        settings.set("options/gridColor", (int)gridColor);
        settings.set("options/gridThickness", gridThickness);
        settings.set("options/checkerColor1", (int)checkerColor1);
        settings.set("options/checkerColor2", (int)checkerColor2);
        settings.set("options/bgFillColor", (int)bgFillColor);
        settings.set("histogram/mode", (int)histogramMode);
        settings.set("histogram/background", (int)histogramBackground);
        settings.set("navigator/show", showNavigator);
        settings.set("navigator/position", (int)navigatorPosition);
        settings.set("inspector/radius", inspectorRadius);
    }

    void ImageView::loadViewState(UI::ViewSettings const& settings)
    {
        backgroundMode = (BackgroundMode)settings.get<int>("options/backgroundMode");
        checkerSize = settings.get<int>("options/checkerSize");
        framesThumbSize = settings.get<int>("frames/thumbSize");
        keepFramed = settings.get<bool>("view/keepFramed");
        showGrid = settings.get<bool>("options/showGrid");
        gridStep = settings.get<int>("options/gridStep");
        gridColor = (ImU32)settings.get<int>("options/gridColor");
        gridThickness = settings.get<float>("options/gridThickness");
        checkerColor1 = (ImU32)settings.get<int>("options/checkerColor1");
        checkerColor2 = (ImU32)settings.get<int>("options/checkerColor2");
        bgFillColor = (ImU32)settings.get<int>("options/bgFillColor");
        slashDirection = (SlashDirection)settings.get<int>("options/slashDirection");
        slashThickness = settings.get<int>("options/slashThickness");
        histogramMode = (HistogramMode)settings.get<int>("histogram/mode");
        histogramBackground = (HistogramBackground)settings.get<int>("histogram/background");
        showNavigator = settings.get<bool>("navigator/show");
        navigatorPosition = (NavigatorPosition)settings.get<int>("navigator/position");
        inspectorRadius = settings.get<int>("inspector/radius");
    }

    void ImageView::renderPixelInspectorPanel()
    {
        if (!loaded || textureWidth <= 0 || textureHeight <= 0)
        {
            ImGui::text("No image");
            return;
        }

        if (UI::Toolbar::begin("InspectorToolBar"))
        {
            if (ImGui::button(inspectorPickMode ? "Picking" : "$(edit-sparkle) Pick"))
            {
                inspectorPickMode = !inspectorPickMode;
                inspectorJustActivated = inspectorPickMode;
            }

            if (ImGui::isItemHovered())
            {
                ImGui::setTooltip("Click then choose a pixel in the image");
            }

            UI::renderVerticalSeparator();
            ImGui::sameLine();
            ImGui::alignTextToFramePadding();
            ImGui::text("Radius:");
            ImGui::sameLine();
            ImGui::setNextItemWidth(140);
            ImGui::SliderInt("##insp_radius", &inspectorRadius, 1, 15);

            UI::Toolbar::end();
        }

        // Handle pick cancel via ESC from this panel
        if (inspectorPickMode && ImGui::IsKeyPressed(ImGuiKey_Escape))
        {
            inspectorPickMode = false;
        }

        int centerX = (inspectorX >= 0 && inspectorY >= 0) ? inspectorX : mousePixelX;
        int centerY = (inspectorX >= 0 && inspectorY >= 0) ? inspectorY : mousePixelY;
        bool hasCoord = (centerX >= 0 && centerY >= 0);

        if (!hasCoord)
        {
            ImGui::text("Hover the image to inspect.");
            return;
        }

        int gridR = std::max(1, inspectorRadius);
        int cells = gridR * 2 + 1;

        ImVec2 avail = ImGui::getContentSize();
        ImGuiStyle const& style = ImGui::getStyle();

        float const padding = 8.0f;
        float const reserveBelow = 140.0f;
        float const availW = std::max(1.0f, avail.x - padding * 2.0f - style.ScrollbarSize);
        float const availH = std::max(1.0f, avail.y - reserveBelow - padding * 2.0f);
        float cellSize = std::floor(std::max(8.0f, std::min(availW / cells, availH / cells)));
        float gridW = cellSize * cells;
        float gridH = cellSize * cells;

        ImVec2 p0 = ImGui::GetCursorScreenPos();

        p0.x = std::floor(p0.x);
        p0.y = std::floor(p0.y);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        drawAlphaChecker(dl, p0, ImVec2(gridW, gridH));

        for (int gy = -gridR; gy <= gridR; ++gy)
        {
            for (int gx = -gridR; gx <= gridR; ++gx)
            {
                int sx = std::clamp(centerX + gx, 0, textureWidth - 1);
                int sy = std::clamp(centerY + gy, 0, textureHeight - 1);

                auto pixels = samplePixelRGBAAt(sx, sy);
                ImU32 col = IM_COL32(pixels[0], pixels[1], pixels[2], pixels[3]);

                float x = p0.x + (gx + gridR) * cellSize;
                float y = p0.y + (gy + gridR) * cellSize;
                ImVec2 a(x, y);
                ImVec2 b(x + cellSize, y + cellSize);

                dl->AddRectFilled(a, b, col);
                dl->AddRect(a, b, IM_COL32(40, 40, 40, 255));
            }
        }

        // Highlight center cell
        float cx = p0.x + gridR * cellSize;
        float cy = p0.y + gridR * cellSize;
        dl->AddRect(ImVec2(cx, cy), ImVec2(cx + cellSize, cy + cellSize), IM_COL32(255, 0, 0, 255), 0.0f, 0, 2.0f);

        ImGui::dummy(ImVec2(gridW, gridH));

        auto centerRGBA = samplePixelRGBAAt(centerX, centerY);
        float cf[4] = {centerRGBA[0] / 255.0f, centerRGBA[1] / 255.0f, centerRGBA[2] / 255.0f, centerRGBA[3] / 255.0f};

        // Preview reflecting alpha
        {
            ImVec2 pos = ImGui::GetCursorScreenPos();
            ImDrawList* dl2 = ImGui::GetWindowDrawList();
            ImVec2 size(72, 24);
            drawAlphaChecker(dl2, pos, size);

            ImU32 over = IM_COL32(centerRGBA[0], centerRGBA[1], centerRGBA[2], centerRGBA[3]);
            dl2->AddRectFilled(pos, ImVec2(pos.x + size.x, pos.y + size.y), over);
            dl2->AddRect(pos, ImVec2(pos.x + size.x, pos.y + size.y), IM_COL32(60, 60, 60, 255));
            ImGui::invisibleButton("##insp_preview", size);
        }

        String hex;
        char hexBuffer[32];
        snprintf(hexBuffer, sizeof(hexBuffer), "#%02X%02X%02X%02X", centerRGBA[0], centerRGBA[1], centerRGBA[2], centerRGBA[3]);
        hex = hexBuffer;

        ImGui::sameLine();
        ImGui::setNextItemWidth(180);
        ImGui::inputText("##insp_readonly", hex, ImGui::InputTextFlags::ReadOnly);

        ImGui::sameLine();

        if (ImGui::button("$(copy)"))
        {
            MOSAIC_REQUIRE_SERVICE(systemService, SystemService);
            systemService.copyToClipboard(hex);
        }

        ImGui::sameLine();

        ImGui::textFormat("X:{}  Y:{}", centerX, centerY);

        // Sliders like the color extension (RGB + A)
        float r01 = centerRGBA[0] / 255.0f;
        float g01 = centerRGBA[1] / 255.0f;
        float b01 = centerRGBA[2] / 255.0f;
        float a01 = centerRGBA[3] / 255.0f;

        ImGui::alignTextToFramePadding();
        ImGui::text("R");

        ImGui::sameLine();

        drawGradientBarReadOnly("##insp_r", r01, IM_COL32(0, 0, 0, 255), IM_COL32(255, 0, 0, 255));
        ImGui::alignTextToFramePadding();
        ImGui::text("G");

        ImGui::sameLine();

        drawGradientBarReadOnly("##insp_g", g01, IM_COL32(0, 0, 0, 255), IM_COL32(0, 255, 0, 255));
        ImGui::alignTextToFramePadding();
        ImGui::text("B");

        ImGui::sameLine();

        drawGradientBarReadOnly("##insp_b", b01, IM_COL32(0, 0, 0, 255), IM_COL32(0, 0, 255, 255));
        ImGui::alignTextToFramePadding();
        ImGui::text("A");

        ImGui::sameLine();

        {
            ImDrawList* dl3 = ImGui::GetWindowDrawList();
            ImVec2 pos = ImGui::GetCursorScreenPos();
            float width = 240.0f;
            float ht = ImGui::GetFrameHeight();
            drawAlphaChecker(dl3, pos, ImVec2(width, ht));

            ImU32 leftA = IM_COL32((int)(r01 * 255), (int)(g01 * 255), (int)(b01 * 255), 0);
            ImU32 rightA = IM_COL32((int)(r01 * 255), (int)(g01 * 255), (int)(b01 * 255), 255);
            drawGradientBarReadOnly("##insp_a", a01, leftA, rightA);
        }
    }

    Array<uint8, 4> ImageView::samplePixelRGBAAt(int x, int y) const
    {
        Array<uint8, 4> out{0, 0, 0, 255};
        if (!loaded || x < 0 || y < 0 || x >= imageBuffer.width || y >= imageBuffer.height)
        {
            return out;
        }

        auto& dataService = getService<Data::DataService>();
        auto decoderOption = dataService.getResourceDecoder(getResourceId());
        if (!decoderOption.hasValue())
        {
            return out;
        }

        ImageDecoder* imageDecoder = dynamic_cast<ImageDecoder*>(decoderOption.getValue());
        if (imageDecoder == nullptr)
        {
            return out;
        }

        auto frameBufferResult = imageDecoder->getFrameBuffer(static_cast<int>(currentFrame));
        if (frameBufferResult.isError())
        {
            return out;
        }

        auto const& frameBuffer = frameBufferResult.getValue();
        if (frameBuffer.data == nullptr)
        {
            return out;
        }

        usize idx = static_cast<usize>(y) * static_cast<usize>(imageBuffer.width) + static_cast<usize>(x);

        if (imageBuffer.format == Data::PixelFormat::Indexed8)
        {
            usize const dataSize = static_cast<usize>(frameBuffer.stride) * static_cast<usize>(frameBuffer.height);
            if (idx >= dataSize)
            {
                return out;
            }

            uint8 index = frameBuffer.data[idx];

            if (imageBuffer.palette.hasValue() && !imageBuffer.palette.getValue().isEmpty() && imageBuffer.palette.getValue().getCount() >= 1024)
            {
                usize p = static_cast<usize>(index) * 4;
                Data::Palette const& pal = imageBuffer.palette.getValue();
                out[0] = pal[p + 0];
                out[1] = pal[p + 1];
                out[2] = pal[p + 2];
                out[3] = pal[p + 3];
            }
            else
            {
                out[0] = out[1] = out[2] = index;
                out[3] = 255;
            }

            return out;
        }

        int ch = imageBuffer.channels;
        usize base = idx * static_cast<usize>(ch);
        usize const dataSize = static_cast<usize>(frameBuffer.stride) * static_cast<usize>(frameBuffer.height);

        if (base + static_cast<usize>(ch) <= dataSize)
        {
            uint8 const* s = frameBuffer.data + base;

            if (ch == 1)
            {
                out[0] = out[1] = out[2] = s[0];
                out[3] = 255;
            }
            else if (ch == 2)
            {
                out[0] = out[1] = out[2] = s[0];
                out[3] = s[1];
            }
            else if (ch == 3)
            {
                out[0] = s[0];
                out[1] = s[1];
                out[2] = s[2];
                out[3] = 255;
            }
            else
            {
                out[0] = s[0];
                out[1] = s[1];
                out[2] = s[2];
                out[3] = s[3];
            }
        }

        return out;
    }

    void ImageView::ensureTexture()
    {
        if (!displayNeedsUpdate)
        {
            return;
        }

        displayNeedsUpdate = false;

        if (!loaded)
        {
            destroyTexture();
            return;
        }

        Data::PixelFormat format;
        Vector<uint8> pixels = getFramePixels(currentFrame, format);

        if (pixels.isEmpty())
        {
            destroyTexture();
            return;
        }

        uploadTexture(pixels, imageBuffer.width, imageBuffer.height, format);
    }

    Vector<uint8> ImageView::getFramePixels(usize frameIndex, Data::PixelFormat& outFormat) const
    {
        Vector<uint8> pixels;

        auto& dataService = getService<Data::DataService>();
        auto decoderOption = dataService.getResourceDecoder(getResourceId());
        if (!decoderOption.hasValue())
        {
            return pixels;
        }

        ImageDecoder* imageDecoder = dynamic_cast<ImageDecoder*>(decoderOption.getValue());
        if (imageDecoder == nullptr)
        {
            return pixels;
        }

        auto frameBufferResult = imageDecoder->getFrameBuffer(static_cast<int>(frameIndex));
        if (frameBufferResult.isError())
        {
            return pixels;
        }

        auto const& frameBuffer = frameBufferResult.getValue();
        if (frameBuffer.data == nullptr)
        {
            return pixels;
        }

        outFormat = frameBuffer.format;

        if (frameBuffer.format == Data::PixelFormat::RGB8 ||
            frameBuffer.format == Data::PixelFormat::RGBA8)
        {
            usize const bytesPerRow = static_cast<usize>(frameBuffer.width) * Data::ImageBuffer{.format = frameBuffer.format}.getBytesPerPixel();
            usize const totalBytes = bytesPerRow * static_cast<usize>(frameBuffer.height);
            pixels.resize(totalBytes);

            if (static_cast<usize>(frameBuffer.stride) == bytesPerRow)
            {
                std::memcpy(pixels.asMutablePointer(), frameBuffer.data, totalBytes);
            }
            else
            {
                uint8* dstData = pixels.asMutablePointer();
                for (int y = 0; y < frameBuffer.height; ++y)
                {
                    uint8 const* srcRow = frameBuffer.data + static_cast<usize>(y) * static_cast<usize>(frameBuffer.stride);
                    uint8* dstRow = dstData + static_cast<usize>(y) * bytesPerRow;
                    std::memcpy(dstRow, srcRow, bytesPerRow);
                }
            }
        }
        else
        {
            outFormat = Data::PixelFormat::RGBA8;
            uint8 const* palette = nullptr;
            if (frameIndex < image.frames.getCount() && image.frames[frameIndex].image.palette.hasValue())
            {
                palette = image.frames[frameIndex].image.palette.getValue().asPointer();
            }
            pixels = Graphics::ImageConversions::convertPixelFormat(
                frameBuffer.data, frameBuffer.stride, palette, frameBuffer.width, frameBuffer.height, frameBuffer.format, Data::PixelFormat::RGBA8);
        }

        return pixels;
    }

    void ImageView::destroyTexture()
    {
        if (glTextureId != 0)
        {
            GLuint id = static_cast<GLuint>(glTextureId);
            glDeleteTextures(1, &id);
            glTextureId = 0;
        }
    }

    void ImageView::uploadTexture(Vector<uint8> const& pixels, int width, int height, Data::PixelFormat format)
    {
        destroyTexture();

        GLint internalFormat = GL_RGBA;
        GLenum glFormat = GL_RGBA;

        switch (format)
        {
            case Data::PixelFormat::RGB8:
                internalFormat = GL_RGB;
                glFormat = GL_RGB;
                break;
            case Data::PixelFormat::RGBA8:
                internalFormat = GL_RGBA;
                glFormat = GL_RGBA;
                break;
            case Data::PixelFormat::Gray8:
                internalFormat = GL_RED;
                glFormat = GL_RED;
                break;
            default:
                internalFormat = GL_RGBA;
                glFormat = GL_RGBA;
                break;
        }

        GLuint id = 0;
        glGenTextures(1, &id);
        glBindTexture(GL_TEXTURE_2D, id);

        applyFilterParams(id);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, width, height, 0, glFormat, GL_UNSIGNED_BYTE, pixels.asPointer());
        glBindTexture(GL_TEXTURE_2D, 0);

        glTextureId = id;
        textureWidth = width;
        textureHeight = height;
    }

    void ImageView::ensureMaskResources()
    {
        if (shaderProgram == 0)
        {
            createMaskShader();
        }

        if (maskedTextureId == 0 && glTextureId != 0)
        {
            GLuint id = 0;
            glGenTextures(1, &id);
            glBindTexture(GL_TEXTURE_2D, id);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glBindTexture(GL_TEXTURE_2D, 0);
            maskedTextureId = id;
        }

        if (fbo == 0)
        {
            glGenFramebuffers(1, &fbo);
        }
    }

    void ImageView::destroyMaskResources()
    {
        if (maskedTextureId)
        {
            GLuint id = maskedTextureId;
            glDeleteTextures(1, &id);
            maskedTextureId = 0;
        }

        if (fbo)
        {
            GLuint id = fbo;
            glDeleteFramebuffers(1, &id);
            fbo = 0;
        }

        if (shaderProgram)
        {
            GLuint prog = shaderProgram;
            glDeleteProgram(prog);
            shaderProgram = 0;
        }
    }

    bool ImageView::createMaskShader()
    {
        char const* vs = R"GLSL(
            #version 330
            layout(location=0) in vec2 aPos;
            layout(location=1) in vec2 aUV;
            out vec2 vUV;
            void main(){ vUV=aUV; gl_Position=vec4(aPos,0,1); }
        )GLSL";
        char const* fs = R"GLSL(
            #version 330
            uniform sampler2D uTex;
            uniform bvec4 uMask;
            in vec2 vUV;
            out vec4 FragColor;
            void main(){
                vec4 c = texture(uTex, vUV);
                FragColor = vec4(uMask.r ? c.r : 0.0,
                                 uMask.g ? c.g : 0.0,
                                 uMask.b ? c.b : 0.0,
                                 uMask.a ? c.a : 1.0);
            }
        )GLSL";

        shaderProgram = Graphics::ShaderUtilities::createProgram(vs, fs);
        return true;
    }

    void ImageView::renderMaskPass()
    {
        if (!shaderProgram || !maskedTextureId || !glTextureId)
        {
            return;
        }

        glBindTexture(GL_TEXTURE_2D, maskedTextureId);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, textureWidth, textureHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        applyFilterParams(maskedTextureId);
        glBindTexture(GL_TEXTURE_2D, 0);

        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, maskedTextureId, 0);
        glViewport(0, 0, textureWidth, textureHeight);
        glUseProgram(shaderProgram);
        glUniform1i(glGetUniformLocation(shaderProgram, "uTex"), 0);
        glUniform4i(glGetUniformLocation(shaderProgram, "uMask"), showR, showG, showB, showA);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, glTextureId);
        applyFilterParams(glTextureId);

        // FullScreen quad
        float verts[] = {-1, -1, 0, 0, 1, -1, 1, 0, 1, 1, 1, 1, -1, 1, 0, 1};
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
    }

    unsigned int ImageView::renderMaskToTexture(unsigned int sourceTextureId, int width, int height)
    {
        ensureMaskResources();
        if (!shaderProgram)
        {
            return sourceTextureId;
        }

        GLuint outTex = 0;
        glGenTextures(1, &outTex);
        glBindTexture(GL_TEXTURE_2D, outTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glBindTexture(GL_TEXTURE_2D, 0);

        if (fbo == 0)
            glGenFramebuffers(1, &fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, outTex, 0);
        glViewport(0, 0, width, height);
        glUseProgram(shaderProgram);
        glUniform1i(glGetUniformLocation(shaderProgram, "uTex"), 0);
        glUniform4i(glGetUniformLocation(shaderProgram, "uMask"), showR, showG, showB, showA);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, sourceTextureId);

        float verts[] = {-1, -1, 0, 0, 1, -1, 1, 0, 1, 1, 1, 1, -1, 1, 0, 1};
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
        return outTex;
    }

    void ImageView::applyFilterParams(unsigned int /*textureId*/) const
    {
        // Assumes texture is already bound. Do not change binding state here.
        GLint minMode = (filterMode == FilterMode::Nearest) ? GL_NEAREST : GL_LINEAR;
        GLint magMode = (filterMode == FilterMode::Nearest) ? GL_NEAREST : GL_LINEAR;
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, minMode);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, magMode);
    }

    void ImageView::onKeyPressed(int key, [[maybe_unused]] int mods)
    {
        switch (key)
        {
            case GLFW_KEY_1:
                zoomTo100();
                break;

            case GLFW_KEY_E:
                zoomToFill();
                break;

            case GLFW_KEY_MINUS:
            case GLFW_KEY_KP_SUBTRACT:
                zoomOut();
                break;

            case GLFW_KEY_EQUAL:
            case GLFW_KEY_KP_ADD:
                zoomIn();
                break;

            case GLFW_KEY_F:
                frameContent();
                break;
        }

        if (!animated || image.frames.isEmpty())
        {
            return;
        }

        switch (key)
        {
            case GLFW_KEY_SPACE:
                playPauseAnimation();
                break;

            case GLFW_KEY_S:
                stopAnimation();
                break;

            case GLFW_KEY_HOME:
                goToFirstFrame();
                break;

            case GLFW_KEY_END:
                goToLastFrame();
                break;

            case GLFW_KEY_LEFT:
            case GLFW_KEY_UP:
                goToPreviousFrame();
                break;

            case GLFW_KEY_RIGHT:
            case GLFW_KEY_DOWN:
                goToNextFrame();
                break;
        }
    }

    void ImageView::setFrame(usize index)
    {
        if (image.frames.isEmpty())
        {
            return;
        }

        index = std::min(index, image.frames.getCount() - 1);
        currentFrame = index;
        frameTimer = 0.0f;

        imageBuffer = image.frames[currentFrame].image;
        textureWidth = imageBuffer.width;
        textureHeight = imageBuffer.height;
        displayNeedsUpdate = true;
        histogramNeedsUpdate = true;
        defaultZoomApplied = false;
        scrollToCurrentFrameRequested = true;
    }

    void ImageView::goToFirstFrame()
    {
        playing = false;

        setFrame(0);
    }

    void ImageView::goToLastFrame()
    {
        playing = false;

        if (!image.frames.isEmpty())
        {
            setFrame(image.frames.getCount() - 1);
        }
    }

    void ImageView::goToPreviousFrame()
    {
        playing = false;

        if (image.frames.isEmpty())
        {
            return;
        }

        if (currentFrame > 0)
        {
            setFrame(currentFrame - 1);
        }
        else if (loop)
        {
            setFrame(image.frames.getCount() - 1);
        }
    }

    void ImageView::goToNextFrame()
    {
        playing = false;

        if (image.frames.isEmpty())
        {
            return;
        }

        if (currentFrame + 1 < image.frames.getCount())
        {
            setFrame(currentFrame + 1);
        }
        else if (loop)
        {
            setFrame(0);
        }
    }

    void ImageView::playPauseAnimation()
    {
        playing = !playing;
    }

    void ImageView::stopAnimation()
    {
        playing = false;
        setFrame(0);
    }

    void ImageView::frameContent()
    {
        pendingZoomAction = PendingZoomAction::Fit;
    }

    void ImageView::zoomOut()
    {
        presetIndex = 3;
        zoomPercent *= 0.9f;
        zoomPercent = std::clamp(zoomPercent, 5.0f, fillZoomPercentCap);
    }

    void ImageView::zoomIn()
    {
        presetIndex = 3;
        zoomPercent *= 1.1f;
        zoomPercent = std::clamp(zoomPercent, 5.0f, fillZoomPercentCap);
    }

    void ImageView::zoomTo100()
    {
        presetIndex = 3;
        zoomPercent = 100.0f;
        resetViewRequested = true;
    }

    void ImageView::zoomToFill()
    {
        pendingZoomAction = PendingZoomAction::Fill;
    }
}
