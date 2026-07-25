#pragma once

#include "Mosaic/Core/Common.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Core/Types.hpp"
#include "Mosaic/Core/Foundation.hpp"

namespace Mosaic
{
    namespace ImageUtilities
    {
        struct ImageData
        {
            Vector<uint8> pixels;  // RGBA format
            int width = 0;
            int height = 0;
            int channels = 0;
        };

        ImageData loadImageFromFile(String const& path);

        ImageData loadImageFromMemory(uint8 const* data, size_t size);

        uint32 createGLTexture(ImageData const& imageData);

        bool drawImageWithFallback(
            uint32 textureId,
            int imageWidth,
            int imageHeight,
            float displaySize,
            StringView fallbackEmoji);

        class TextureData
        {
        public:
            TextureData() = default;

            TextureData(TextureData&& other)
                : textureId(other.textureId)
                , width(other.width)
                , height(other.height)
            {
                other.textureId = 0;
                other.width = 0;
                other.height = 0;
            }

            // Move assignment
            TextureData& operator=(TextureData&& other)
            {
                if (this != &other)
                {
                    release();
                    textureId = other.textureId;
                    width = other.width;
                    height = other.height;
                    other.textureId = 0;
                    other.width = 0;
                    other.height = 0;
                }
                return *this;
            }

            // Disable copy operations to prevent double deletion
            MOSAIC_NON_COPYABLE(TextureData)

            // Destructor with automatic cleanup
            ~TextureData()
            {
                release();
            }

            // Explicit release
            void release();

            // Check if texture is loaded
            bool isLoaded() const
            {
                return textureId != 0;
            }

            // Getters
            uint32 getId() const
            {
                return textureId;
            }
            int getWidth() const
            {
                return width;
            }
            int getHeight() const
            {
                return height;
            }

        private:
            friend bool ensureTextureLoaded(TextureData& cached, String const& path);
            friend bool assignTextureFromImageData(TextureData& cached, ImageData const& imageData);
            uint32 textureId = 0;
            int width = 0;
            int height = 0;
            bool loadFailed = false;
        };

        bool ensureTextureLoaded(TextureData& cached, String const& path);

        bool assignTextureFromImageData(TextureData& cached, ImageData const& imageData);

        // Animated GIF support
        struct AnimatedFrame
        {
            Vector<uint8> pixels;  // RGBA format
            int width = 0;
            int height = 0;
            int delayMs = 100;  // Frame delay in milliseconds
        };

        struct AnimatedGifData
        {
            Vector<AnimatedFrame> frames;
            int width = 0;
            int height = 0;
            bool loop = true;
            int totalDurationMs = 0;
        };

        AnimatedGifData loadAnimatedGif(String const& path);

        class AnimatedTextureData
        {
        public:
            AnimatedTextureData() = default;
            AnimatedTextureData(AnimatedTextureData&& other);
            AnimatedTextureData& operator=(AnimatedTextureData&& other);

            MOSAIC_NON_COPYABLE(AnimatedTextureData)
            ~AnimatedTextureData();

            void release();
            bool isLoaded() const
            {
                return !textureIds.isEmpty();
            }
            size_t getFrameCount() const
            {
                return textureIds.getCount();
            }
            uint32 getFrameTexture(size_t frameIndex) const;
            int getWidth() const
            {
                return width;
            }
            int getHeight() const
            {
                return height;
            }
            int getFrameDelayMs(size_t frameIndex) const;
            bool isLooping() const
            {
                return loop;
            }

        private:
            friend bool ensureAnimatedTextureLoaded(AnimatedTextureData& cached, String const& path);
            Vector<uint32> textureIds;
            Vector<int> frameDelays;
            int width = 0;
            int height = 0;
            bool loop = true;
        };

        bool ensureAnimatedTextureLoaded(AnimatedTextureData& cached, String const& path);
    }
}
