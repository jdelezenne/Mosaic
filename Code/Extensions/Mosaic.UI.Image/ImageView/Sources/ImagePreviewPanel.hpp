#pragma once

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/UI/PreviewProvider.hpp"

namespace Mosaic
{
    class ImageDecoder;
}

namespace Mosaic::UI
{
    struct ImagePreviewPanel : public UI::PreviewPanel
    {
    private:
        SharedPtr<Data::Decoder> decoder;
        Mosaic::ImageDecoder* imageDecoder = nullptr;
        Data::Image const* image = nullptr;
        Data::ImageBuffer const* imageBuffer = nullptr;

        unsigned int glTextureId = 0;
        int textureWidth = 0;
        int textureHeight = 0;

        Vector<uint8> pixels;
        Vector<Vector<uint8>> convertedFrameCache;
        bool textureDirty = false;
        bool textureReady = false;

        int currentFrame = 0;
        float frameAccumulatorMs = 0.0f;

        UI::PreviewBackgroundMode backgroundMode = UI::PreviewBackgroundMode::Checkered;
        bool hasBackgroundOverride = false;
        enum class FilterMode
        {
            Nearest,
            Linear,
        };
        FilterMode filterMode = FilterMode::Nearest;

    public:
        ~ImagePreviewPanel();

        bool load(Data::DataHandle const& handle) override;
        void render(ImVec2 avail, UI::PreviewRenderMode renderMode, UI::PreviewBackgroundMode backgroundMode) override;

        void setBackgroundMode(UI::PreviewBackgroundMode mode)
        {
            backgroundMode = mode;
        }

    private:
        void releaseTexture();
        void uploadTextureRGBA8(unsigned char const* pixels, int width, int height, int strideBytes);
    };
}
