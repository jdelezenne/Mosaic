#include "ImagePreviewPanel.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Data/Decoder.hpp"
#include "Mosaic/Data/ImageDecoder.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/Graphics/GraphicsUtilities.hpp"
#include "Mosaic/Graphics/ImageConversions.hpp"
#include "Mosaic/UI/ColorConversion.hpp"
#include "Mosaic/UI/Common.hpp"
#include "Mosaic/UI/ImGui.hpp"

namespace Mosaic::UI
{
    ImagePreviewPanel::~ImagePreviewPanel()
    {
        releaseTexture();
    }

    bool ImagePreviewPanel::load(Data::DataHandle const& handle)
    {
        releaseTexture();

        imageBuffer = nullptr;
        image = nullptr;
        imageDecoder = nullptr;
        decoder = nullptr;
        currentFrame = 0;
        frameAccumulatorMs = 0.0f;
        pixels.removeAll();
        convertedFrameCache.removeAll();
        textureDirty = false;
        textureReady = false;

        if (handle.getType().typeId == MOSAIC_TYPE_ID(Data::Image))
        {
            this->decoder = handle.getDecoder();
            auto decoderRaw = handle.getDecoder();
            image = decoderRaw ? static_cast<Data::Image const*>(decoderRaw->getData()) : nullptr;
            if (image == nullptr || image->frames.isEmpty())
            {
                return false;
            }
            imageBuffer = &image->frames.front().image;
            imageDecoder = dynamic_cast<ImageDecoder*>(decoder.get());
            if (imageDecoder != nullptr)
            {
                convertedFrameCache.reserve(image->frames.getCount());
                for (usize i = 0; i < image->frames.getCount(); ++i)
                {
                    auto frameBufferResult = imageDecoder->getFrameBuffer(static_cast<int>(i));
                    if (!frameBufferResult.isError())
                    {
                        auto const& fb = frameBufferResult.getValue();
                        auto const& frameImage = image->frames[i].image;
                        uint8 const* palettePtr = frameImage.palette.hasValue() ? frameImage.palette.getValue().asPointer() : nullptr;
                        Vector<uint8> converted = Graphics::ImageConversions::convertPixelFormat(
                            fb.data, fb.stride, palettePtr, frameImage.width, frameImage.height, fb.format, Data::PixelFormat::RGBA8);
                        convertedFrameCache.pushBack(std::move(converted));
                    }
                    else
                    {
                        convertedFrameCache.pushBack(Vector<uint8>());
                    }
                }
                if (!convertedFrameCache.isEmpty() && !convertedFrameCache[0].isEmpty())
                {
                    pixels = convertedFrameCache[0];
                }
            }
            textureDirty = true;
            return true;
        }

        return false;
    }

    void ImagePreviewPanel::render(ImVec2 avail, UI::PreviewRenderMode renderMode, UI::PreviewBackgroundMode backgroundMode)
    {
        if (image == nullptr || image->frames.isEmpty())
        {
            ImGui::text("No image");
            return;
        }

        if (image->isAnimated())
        {
            bool const allowAnimation = (renderMode != UI::PreviewRenderMode::Thumbnail);
            if (allowAnimation)
            {
                bool const isThumbnailMode = (renderMode == UI::PreviewRenderMode::ThumbnailLive);
                bool shouldUpdateFrame = true;

                if (isThumbnailMode)
                {
                    bool const animateHoverOnly = ExtensionSettings::get<bool>("Mosaic.UI.Files", "animateThumbnailsHoverOnly");
                    
                    if (animateHoverOnly)
                    {
                        ImVec2 const cursorPos = ImGui::GetCursorScreenPos();
                        float const thumbnailSize = std::max(1.0f, std::min(avail.x, avail.y));
                        ImVec2 const mousePos = ImGui::GetIO().MousePos;
                        bool const isHovered = mousePos.x >= cursorPos.x && mousePos.x <= (cursorPos.x + thumbnailSize) &&
                                              mousePos.y >= cursorPos.y && mousePos.y <= (cursorPos.y + thumbnailSize);
                        
                        shouldUpdateFrame = isHovered;
                    }
                }

                if (shouldUpdateFrame)
                {
                    float const dtMs = ImGui::GetIO().DeltaTime * 1000.0f;
                    frameAccumulatorMs += dtMs;
                    auto const& cur = image->frames[static_cast<size_t>(currentFrame) % image->frames.getCount()];
                    int const curDur = std::max(1, cur.durationMs.getValueOr(100));
                    if (frameAccumulatorMs >= static_cast<float>(curDur))
                    {
                        frameAccumulatorMs = std::fmod(frameAccumulatorMs, static_cast<float>(curDur));
                        currentFrame = (currentFrame + 1) % static_cast<int>(image->frames.getCount());
                        imageBuffer = &image->frames[static_cast<size_t>(currentFrame)].image;
                        
                        if (currentFrame < static_cast<int>(convertedFrameCache.getCount()) && !convertedFrameCache[currentFrame].isEmpty())
                        {
                            pixels = convertedFrameCache[currentFrame];
                        }
                        else
                        {
                            pixels.removeAll();
                        }
                        textureDirty = true;
                    }
                }
            }
        }

        if (textureDirty && pixels.isEmpty() && imageBuffer != nullptr && imageDecoder != nullptr)
        {
            if (currentFrame < static_cast<int>(convertedFrameCache.getCount()) && !convertedFrameCache[currentFrame].isEmpty())
            {
                pixels = convertedFrameCache[currentFrame];
            }
            else
            {
                auto frameBufferResult = imageDecoder->getFrameBuffer(currentFrame);
                if (!frameBufferResult.isError())
                {
                    auto const& fb = frameBufferResult.getValue();
                    uint8 const* palettePtr = imageBuffer->palette.hasValue() ? imageBuffer->palette.getValue().asPointer() : nullptr;
                    pixels = Graphics::ImageConversions::convertPixelFormat(
                        fb.data, fb.stride, palettePtr, imageBuffer->width, imageBuffer->height, fb.format, Data::PixelFormat::RGBA8);
                }
            }
        }

        // Upload pending texture on UI thread
        if (textureDirty && !pixels.isEmpty())
        {
            int w = imageBuffer != nullptr ? imageBuffer->width : image->frames.front().image.width;
            int h = imageBuffer != nullptr ? imageBuffer->height : image->frames.front().image.height;
            int stride = imageBuffer != nullptr ? imageBuffer->stride : image->frames.front().image.stride;
            uploadTextureRGBA8(pixels.asPointer(), w, h, stride);
            if (glTextureId != 0u)
            {
                glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(glTextureId));
                if (filterMode == FilterMode::Nearest)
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
                textureDirty = false;
                textureReady = true;
            }
        }

        int const imageBufferW = std::max(1, imageBuffer != nullptr ? imageBuffer->width : image->frames.front().image.width);
        int const imageBufferH = std::max(1, imageBuffer != nullptr ? imageBuffer->height : image->frames.front().image.height);
        float const aspect = static_cast<float>(imageBufferH) / static_cast<float>(imageBufferW);

        bool const isThumb = (renderMode == UI::PreviewRenderMode::Thumbnail) || (renderMode == UI::PreviewRenderMode::ThumbnailLive);
        float boxW = isThumb ? std::max(1.0f, std::min(avail.x, avail.y)) : std::max(1.0f, avail.x);
        float boxH = isThumb ? std::max(1.0f, std::min(avail.x, avail.y)) : std::max(1.0f, avail.x * aspect);

        ImDrawList* draw = ImGui::GetWindowDrawList();
        ImVec2 pos = ImGui::GetCursorScreenPos();
        ImVec2 const bgMin = pos;
        ImVec2 const bgMax = ImVec2(pos.x + boxW, pos.y + boxH);
        draw->PushClipRect(bgMin, bgMax, true);
        bool const isThumbBg = (renderMode == UI::PreviewRenderMode::Thumbnail) || (renderMode == UI::PreviewRenderMode::ThumbnailLive);
        if (!hasBackgroundOverride)
        {
            this->backgroundMode = backgroundMode;
        }
        UI::PreviewBackgroundMode const bgModeToUse = hasBackgroundOverride ? this->backgroundMode : backgroundMode;
        if (isThumbBg)
        {
            if (bgModeToUse == UI::PreviewBackgroundMode::Checkered)
            {
                int checkerSize = ExtensionSettings::get<int>("thumbnailCheckerSize");
                if (checkerSize <= 0)
                {
                    checkerSize = 8;
                }
                Mosaic::Color checkerColor1 = ExtensionSettings::get<Mosaic::Color>("thumbnailCheckerColor1");
                Mosaic::Color checkerColor2 = ExtensionSettings::get<Mosaic::Color>("thumbnailCheckerColor2");
                ImU32 col1 = (checkerColor1.alpha > 0) ? ImGui::ColorConvertFloat4ToU32(UI::toImVec4(checkerColor1)) : IM_COL32(200, 200, 200, 255);
                ImU32 col2 = (checkerColor2.alpha > 0) ? ImGui::ColorConvertFloat4ToU32(UI::toImVec4(checkerColor2)) : IM_COL32(150, 150, 150, 255);
                Graphics::DrawUtilities::drawCheckeredBackground(draw, bgMin, ImVec2(boxW, boxH), checkerSize, col1, col2);
            }
            else if (bgModeToUse == UI::PreviewBackgroundMode::Filled)
            {
                Mosaic::Color fillColor = ExtensionSettings::get<Mosaic::Color>("thumbnailFillColor");
                ImU32 col = (fillColor.alpha > 0) ? ImGui::ColorConvertFloat4ToU32(UI::toImVec4(fillColor)) : IM_COL32(235, 235, 235, 255);
                draw->AddRectFilled(bgMin, bgMax, col);
            }
            else if (bgModeToUse == UI::PreviewBackgroundMode::Slashed)
            {
                int slashThickness = ExtensionSettings::get<int>("thumbnailSlashThickness");
                if (slashThickness <= 0)
                {
                    slashThickness = 12;
                }
                String slashDir = ExtensionSettings::get<String>("thumbnailSlashDirection");
                bool forward = (slashDir != "Backward");
                Graphics::DrawUtilities::drawSlashedBackground(draw, bgMin, bgMax, IM_COL32(235, 235, 235, 255), IM_COL32(180, 180, 180, 255), static_cast<float>(slashThickness), forward);
            }
        }
        else
        {
            if (bgModeToUse == PreviewBackgroundMode::Filled)
            {
                draw->AddRectFilled(bgMin, bgMax, IM_COL32(235, 235, 235, 255));
            }
            else if (bgModeToUse == PreviewBackgroundMode::Checkered)
            {
                Graphics::DrawUtilities::drawCheckeredBackground(draw, bgMin, ImVec2(boxW, boxH), 8, IM_COL32(200, 200, 200, 255), IM_COL32(150, 150, 150, 255));
            }
            else if (bgModeToUse == PreviewBackgroundMode::Slashed)
            {
                Graphics::DrawUtilities::drawSlashedBackground(draw, bgMin, bgMax, IM_COL32(235, 235, 235, 255), IM_COL32(180, 180, 180, 255), 8.0f, true);
            }
        }
        draw->PopClipRect();

        if (textureReady && glTextureId != 0 && textureWidth > 0 && textureHeight > 0)
        {
            float drawW = boxW;
            float drawH = boxW * aspect;
            if (drawH > boxH)
            {
                drawH = boxH;
                drawW = boxH / aspect;
            }
            ImVec2 imageBufferPos = ImVec2(pos.x + (boxW - drawW) * 0.5f, pos.y + (boxH - drawH) * 0.5f);
            ImGui::setCursorScreenPos(imageBufferPos);
            ImGui::Image(reinterpret_cast<ImTextureID>(static_cast<uint64>(glTextureId)), ImVec2(drawW, drawH));
        }
        else
        {
            ImGui::dummy(ImVec2(boxW, boxH));
        }

        if (renderMode == UI::PreviewRenderMode::Preview)
        {
            ImVec2 end = ImVec2(pos.x + boxW, pos.y + boxH);
            ImVec2 mouse = ImGui::GetIO().MousePos;
            bool hovered = mouse.x >= pos.x && mouse.x <= end.x && mouse.y >= pos.y && mouse.y <= end.y;
            if (hovered)
            {
                ImGui::setCursorScreenPos(ImVec2(end.x - 28.0f, pos.y + 4.0f));
                if (ImGui::button("$(tools)"))
                {
                    ImGui::openPopup("ImagePreviewOptions");
                }
                if (ImGui::beginPopup("ImagePreviewOptions"))
                {
                    ImGui::menuItem("Filtering", "", false, false);
                    bool const isNearest = (filterMode == FilterMode::Nearest);
                    bool const isLinear = (filterMode == FilterMode::Linear);

                    if (ImGui::menuItem("Nearest", "", isNearest))
                    {
                        filterMode = FilterMode::Nearest;
                        if (glTextureId != 0u)
                        {
                            glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(glTextureId));
                            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
                            glBindTexture(GL_TEXTURE_2D, 0);
                        }
                    }

                    if (ImGui::menuItem("Linear", "", isLinear))
                    {
                        filterMode = FilterMode::Linear;
                        if (glTextureId != 0u)
                        {
                            glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(glTextureId));
                            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                            glBindTexture(GL_TEXTURE_2D, 0);
                        }
                    }
                    ImGui::separator();
                    ImGui::menuItem("Background", "", false, false);
                    int bgMode = static_cast<int>(this->backgroundMode);

                    if (ImGui::menuItem("Transparent", "", bgMode == 0))
                    {
                        this->backgroundMode = PreviewBackgroundMode::Transparent;
                        hasBackgroundOverride = true;
                    }

                    if (ImGui::menuItem("Filled", "", bgMode == 1))
                    {
                        this->backgroundMode = PreviewBackgroundMode::Filled;
                        hasBackgroundOverride = true;
                    }

                    if (ImGui::menuItem("Checkered", "", bgMode == 2))
                    {
                        this->backgroundMode = PreviewBackgroundMode::Checkered;
                        hasBackgroundOverride = true;
                    }

                    if (ImGui::menuItem("Slashed", "", bgMode == 3))
                    {
                        this->backgroundMode = PreviewBackgroundMode::Slashed;
                        hasBackgroundOverride = true;
                    }
                    ImGui::endPopup();
                }
                ImGui::setCursorScreenPos(ImVec2(pos.x, end.y));
                ImGui::dummy(ImVec2(1.0f, 1.0f));
            }
        }
    }

    void ImagePreviewPanel::releaseTexture()
    {
        if (glTextureId != 0)
        {
            if (ImGui::GetCurrentContext() != nullptr)
            {
                GLuint id = static_cast<GLuint>(glTextureId);
                glDeleteTextures(1, &id);
            }
            glTextureId = 0;
        }
        textureWidth = 0;
        textureHeight = 0;
        textureReady = false;
    }

    void ImagePreviewPanel::uploadTextureRGBA8(unsigned char const* pixels, int width, int height, int strideBytes)
    {
        (void)strideBytes;
        if (glTextureId == 0)
        {
            GLuint id = 0;
            glGenTextures(1, &id);
            glTextureId = id;
            glBindTexture(GL_TEXTURE_2D, id);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        }
        else
        {
            glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(glTextureId));
        }
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
        glBindTexture(GL_TEXTURE_2D, 0);
        textureWidth = width;
        textureHeight = height;
    }
}
